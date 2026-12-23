#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <Xinput.h>
#include <GameInput.h>
#include <algorithm>
#include <array>
#include <mutex>
#include <string>
#include <vector>
#include <cstring>
#include <cctype>

using PFN_XInputGetState = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
using PFN_XInputSetState = DWORD (WINAPI*)(DWORD, XINPUT_VIBRATION*);
using PFN_XInputGetCapabilities = DWORD (WINAPI*)(DWORD, DWORD, XINPUT_CAPABILITIES*);
using PFN_XInputEnable = void (WINAPI*)(BOOL);
using PFN_XInputGetAudioDeviceIds = DWORD (WINAPI*)(DWORD, LPWSTR, UINT*, LPWSTR, UINT*);
using PFN_XInputGetBatteryInformation = DWORD (WINAPI*)(DWORD, BYTE, XINPUT_BATTERY_INFORMATION*);
using PFN_XInputGetKeystroke = DWORD (WINAPI*)(DWORD, DWORD, PXINPUT_KEYSTROKE);

static HMODULE g_module = nullptr, g_systemXinput = nullptr;
static PFN_XInputGetState g_getState = nullptr;
static PFN_XInputSetState g_setState = nullptr;
static PFN_XInputGetCapabilities g_getCapabilities = nullptr;
static PFN_XInputEnable g_enable = nullptr;
static PFN_XInputGetAudioDeviceIds g_getAudioDeviceIds = nullptr;
static PFN_XInputGetBatteryInformation g_getBatteryInformation = nullptr;
static PFN_XInputGetKeystroke g_getKeystroke = nullptr;
static IGameInput* g_gameInput = nullptr;
static GameInputCallbackToken g_deviceCallback = GAMEINPUT_INVALID_CALLBACK_TOKEN_VALUE;
static std::once_flag g_initOnce;
static FILETIME g_configStamp{};
static std::mutex g_deviceMutex;
static std::vector<IGameInputDevice*> g_dualSense;

// The game internally expects the first/default Xbox layout. A preset changes
// the physical key that produces each game action, not the action itself.
struct MappingSpec {
    const wchar_t* key; WORD outputButton1; WORD outputButton2; bool triggerOutput;
    const wchar_t* xbox1; const wchar_t* xbox2;
    const wchar_t* ds51; const wchar_t* ds52;
};
static const std::array<MappingSpec, 16> kMappings = {{
    {L"Map",       XINPUT_GAMEPAD_BACK,           XINPUT_GAMEPAD_BACK,           false, L"Back",     L"Back",     L"Share",    L"Share"},
    {L"Skill",     0,                             0,                             true,  L"LT",       L"LT",       L"L2",       L"L2"},
    {L"Wheel",     XINPUT_GAMEPAD_LEFT_SHOULDER,  XINPUT_GAMEPAD_LEFT_SHOULDER,  false, L"LB",       L"LB",       L"L1",       L"L1"},
    {L"Menu",      XINPUT_GAMEPAD_START,          XINPUT_GAMEPAD_START,          false, L"Start",    L"Start",    L"Options",  L"Options"},
    {L"Absorb",    0,                             0,                             true,  L"RT",       L"RT",       L"R2",       L"R2"},
    {L"Sprint",    XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_A,              false, L"RB",       L"A",        L"R1",       L"Cross"},
    {L"Mount",     XINPUT_GAMEPAD_Y,              XINPUT_GAMEPAD_RIGHT_SHOULDER, false, L"Y",        L"RB",       L"Triangle", L"R1"},
    {L"Execute",   XINPUT_GAMEPAD_B,              XINPUT_GAMEPAD_B,              false, L"B",        L"B",        L"Circle",   L"Circle"},
    {L"Jump",      XINPUT_GAMEPAD_A,              XINPUT_GAMEPAD_Y,              false, L"A",        L"Y",        L"Cross",    L"Triangle"},
    {L"Interact",  XINPUT_GAMEPAD_X,              XINPUT_GAMEPAD_X,              false, L"X",        L"X",        L"Square",   L"Square"},
    {L"Camera",    XINPUT_GAMEPAD_RIGHT_THUMB,    XINPUT_GAMEPAD_RIGHT_THUMB,    false, L"RS",       L"RS",       L"R3",        L"R3"},
    {L"Partner1",  XINPUT_GAMEPAD_DPAD_UP,        XINPUT_GAMEPAD_DPAD_UP,        false, L"DpadUp",   L"DpadUp",   L"DpadUp",    L"DpadUp"},
    {L"Partner2",  XINPUT_GAMEPAD_DPAD_DOWN,      XINPUT_GAMEPAD_DPAD_DOWN,      false, L"DpadDown", L"DpadDown", L"DpadDown",  L"DpadDown"},
    {L"Partner3",  XINPUT_GAMEPAD_DPAD_LEFT,      XINPUT_GAMEPAD_DPAD_LEFT,      false, L"DpadLeft", L"DpadLeft", L"DpadLeft",  L"DpadLeft"},
    {L"Partner4",  XINPUT_GAMEPAD_DPAD_RIGHT,     XINPUT_GAMEPAD_DPAD_RIGHT,     false, L"DpadRight",L"DpadRight",L"DpadRight", L"DpadRight"},
    {L"LeftStick", 0,                             0,                             false, L"LeftStick",L"LeftStick",L"LeftStick", L"LeftStick"}
}};
struct DeviceSettings { bool enabled=true; bool invertLX=false,invertLY=false,invertRX=false,invertRY=false; bool swapSticks=false,swapTriggers=false; };
static DeviceSettings g_xboxSettings, g_ds5Settings;
static std::array<std::wstring,16> g_xboxInputs{}, g_ds5Inputs{};
static int g_xboxPreset=1, g_ds5Preset=1;

static std::wstring ConfigPath() {
    wchar_t path[MAX_PATH]{}; if(!g_module || !GetModuleFileNameW(g_module,path,MAX_PATH)) return L"SilverPalaceController.ini";
    wchar_t* slash=wcsrchr(path,L'\\'); if(slash) *(slash+1)=L'\0'; return std::wstring(path)+L"SilverPalaceController.ini";
}
static WORD ParseButton(const wchar_t* v) {
    if(!v)return 0;
    if(!_wcsicmp(v,L"A")||!_wcsicmp(v,L"Cross"))return XINPUT_GAMEPAD_A;
    if(!_wcsicmp(v,L"B")||!_wcsicmp(v,L"Circle"))return XINPUT_GAMEPAD_B;
    if(!_wcsicmp(v,L"X")||!_wcsicmp(v,L"Square"))return XINPUT_GAMEPAD_X;
    if(!_wcsicmp(v,L"Y")||!_wcsicmp(v,L"Triangle"))return XINPUT_GAMEPAD_Y;
    if(!_wcsicmp(v,L"LB")||!_wcsicmp(v,L"L1"))return XINPUT_GAMEPAD_LEFT_SHOULDER;
    if(!_wcsicmp(v,L"RB")||!_wcsicmp(v,L"R1"))return XINPUT_GAMEPAD_RIGHT_SHOULDER;
    if(!_wcsicmp(v,L"Back")||!_wcsicmp(v,L"Share"))return XINPUT_GAMEPAD_BACK;
    if(!_wcsicmp(v,L"Start")||!_wcsicmp(v,L"Options"))return XINPUT_GAMEPAD_START;
    if(!_wcsicmp(v,L"LS")||!_wcsicmp(v,L"L3"))return XINPUT_GAMEPAD_LEFT_THUMB;
    if(!_wcsicmp(v,L"RS")||!_wcsicmp(v,L"R3"))return XINPUT_GAMEPAD_RIGHT_THUMB;
    if(!_wcsicmp(v,L"DpadUp"))return XINPUT_GAMEPAD_DPAD_UP;
    if(!_wcsicmp(v,L"DpadDown"))return XINPUT_GAMEPAD_DPAD_DOWN;
    if(!_wcsicmp(v,L"DpadLeft"))return XINPUT_GAMEPAD_DPAD_LEFT;
    if(!_wcsicmp(v,L"DpadRight"))return XINPUT_GAMEPAD_DPAD_RIGHT;
    return 0;
}
static bool ReadBool(const wchar_t* s,const wchar_t* k,bool f,const std::wstring& p){return GetPrivateProfileIntW(s,k,f?1:0,p.c_str())!=0;}
static bool ReadBoolFallback(const wchar_t* s,const wchar_t* k,const wchar_t* fs,bool f,const std::wstring& p){wchar_t v[16]{};GetPrivateProfileStringW(s,k,L"",v,16,p.c_str());return v[0]?_wtoi(v)!=0:ReadBool(fs,k,f,p);}
static std::wstring ReadString(const wchar_t* s,const wchar_t* k,const wchar_t* f,const std::wstring& p){wchar_t v[64]{};GetPrivateProfileStringW(s,k,f,v,64,p.c_str());return v;}
static const wchar_t* LegacyKey(size_t i){static const wchar_t* k[]={L"Back",L"LT",L"LB",L"Start",L"RT",L"RB",L"Y",L"B",L"A",L"X",L"RS",L"DpadUp",L"DpadDown",L"DpadLeft",L"DpadRight",L"LeftStick"};return k[i];}
static void LoadInputNames(const wchar_t* ps,const wchar_t* ls,std::array<std::wstring,16>& n,bool ds5,int preset,const std::wstring& p){for(size_t i=0;i<kMappings.size();++i){const wchar_t* f=ds5?(preset==2?kMappings[i].ds52:kMappings[i].ds51):(preset==2?kMappings[i].xbox2:kMappings[i].xbox1);std::wstring v=ReadString(ps,kMappings[i].key,L"",p);if(v.empty()&&i<15)v=ReadString(ls,LegacyKey(i),L"",p);n[i]=v.empty()?f:v;}}
static void LoadDeviceAxes(const wchar_t* s,DeviceSettings& d,const std::wstring& p){d.enabled=ReadBoolFallback(s,L"EnableRemap",L"General",true,p);d.swapSticks=ReadBoolFallback(s,L"SwapSticks",L"Axes",false,p);d.swapTriggers=ReadBoolFallback(s,L"SwapTriggers",L"Axes",false,p);d.invertLX=ReadBoolFallback(s,L"InvertLeftX",L"Axes",false,p);d.invertLY=ReadBoolFallback(s,L"InvertLeftY",L"Axes",false,p);d.invertRX=ReadBoolFallback(s,L"InvertRightX",L"Axes",false,p);d.invertRY=ReadBoolFallback(s,L"InvertRightY",L"Axes",false,p);}
static void RepairLegacyDs5Preset2(const std::wstring& p){
    if(g_ds5Preset!=2)return;
    // Older UI builds wrote the three scheme-2 DS5 rows one row out of order.
    if(g_ds5Inputs[5]==L"Triangle" && g_ds5Inputs[6]==L"Cross" && g_ds5Inputs[8]==L"R1"){
        g_ds5Inputs[5]=L"Cross"; g_ds5Inputs[6]=L"R1"; g_ds5Inputs[8]=L"Triangle";
        WritePrivateProfileStringW(L"DS5Preset2",L"Sprint",L"Cross",p.c_str());
        WritePrivateProfileStringW(L"DS5Preset2",L"Mount",L"R1",p.c_str());
        WritePrivateProfileStringW(L"DS5Preset2",L"Jump",L"Triangle",p.c_str());
    }
}
static void LoadSettings(){const std::wstring p=ConfigPath();g_xboxPreset=(std::clamp)(static_cast<int>(GetPrivateProfileIntW(L"Selection",L"XboxPreset",1,p.c_str())),1,2);g_ds5Preset=(std::clamp)(static_cast<int>(GetPrivateProfileIntW(L"Selection",L"DS5Preset",1,p.c_str())),1,2);std::wstring xs=L"XboxPreset"+std::to_wstring(g_xboxPreset), ds=L"DS5Preset"+std::to_wstring(g_ds5Preset);LoadInputNames(xs.c_str(),L"XboxButtons",g_xboxInputs,false,g_xboxPreset,p);LoadInputNames(ds.c_str(),L"DS5Buttons",g_ds5Inputs,true,g_ds5Preset,p);RepairLegacyDs5Preset2(p);LoadDeviceAxes(L"XboxAxes",g_xboxSettings,p);LoadDeviceAxes(L"DS5Axes",g_ds5Settings,p);}
static BYTE SourceValue(const XINPUT_STATE& s,const std::wstring& v){if(!_wcsicmp(v.c_str(),L"LT")||!_wcsicmp(v.c_str(),L"L2"))return s.Gamepad.bLeftTrigger;if(!_wcsicmp(v.c_str(),L"RT")||!_wcsicmp(v.c_str(),L"R2"))return s.Gamepad.bRightTrigger;return (s.Gamepad.wButtons&ParseButton(v.c_str()))?255:0;}
static void MapState(XINPUT_STATE* st,const DeviceSettings& d,const std::array<std::wstring,16>& in,int preset){if(!st||!d.enabled)return;const XINPUT_STATE src=*st;st->Gamepad.wButtons=0;st->Gamepad.bLeftTrigger=st->Gamepad.bRightTrigger=0;for(size_t i=0;i<15;++i)if(SourceValue(src,in[i]))st->Gamepad.wButtons|=(preset==2?kMappings[i].outputButton2:kMappings[i].outputButton1);for(size_t i=0;i<16;++i)if(kMappings[i].triggerOutput){BYTE x=SourceValue(src,in[i]);if(i==1)st->Gamepad.bLeftTrigger=(std::max)(st->Gamepad.bLeftTrigger,x);if(i==4)st->Gamepad.bRightTrigger=(std::max)(st->Gamepad.bRightTrigger,x);}st->Gamepad.sThumbLX=src.Gamepad.sThumbLX;st->Gamepad.sThumbLY=src.Gamepad.sThumbLY;st->Gamepad.sThumbRX=src.Gamepad.sThumbRX;st->Gamepad.sThumbRY=src.Gamepad.sThumbRY;if(d.swapSticks){std::swap(st->Gamepad.sThumbLX,st->Gamepad.sThumbRX);std::swap(st->Gamepad.sThumbLY,st->Gamepad.sThumbRY);}if(d.swapTriggers)std::swap(st->Gamepad.bLeftTrigger,st->Gamepad.bRightTrigger);if(d.invertLX)st->Gamepad.sThumbLX=(SHORT)-st->Gamepad.sThumbLX;if(d.invertLY)st->Gamepad.sThumbLY=(SHORT)-st->Gamepad.sThumbLY;if(d.invertRX)st->Gamepad.sThumbRX=(SHORT)-st->Gamepad.sThumbRX;if(d.invertRY)st->Gamepad.sThumbRY=(SHORT)-st->Gamepad.sThumbRY;}
static bool IsDualSenseInfo(const GameInputDeviceInfo* i){
    if(!i)return false;
    // Sony USB and Bluetooth descriptors vary by Windows/GameInput version.
    // Keep the known PIDs, then accept Sony wireless names so Bluetooth is not
    // rejected when it reports a different productId.
    if(i->vendorId==0x054C && (i->productId==0x0CE6 || i->productId==0x0DF2 || i->productId==0x0E5F || i->productId==0x0DF2)) return true;
    if(i->displayName && i->displayName->data){
        std::string n=i->displayName->data;
        std::transform(n.begin(),n.end(),n.begin(),[](unsigned char c){return (char)std::tolower(c);});
        if(n.find("dualsense")!=std::string::npos || n.find("wireless controller")!=std::string::npos) return true;
    }
    return false;
}
static void CALLBACK OnDevice(GameInputCallbackToken,void*,IGameInputDevice* dev,uint64_t,GameInputDeviceStatus now,GameInputDeviceStatus){if(!dev||!IsDualSenseInfo(dev->GetDeviceInfo()))return;std::lock_guard<std::mutex> l(g_deviceMutex);auto it=std::find(g_dualSense.begin(),g_dualSense.end(),dev);if(now&GameInputDeviceConnected){if(it==g_dualSense.end()){dev->AddRef();g_dualSense.push_back(dev);}}else if(it!=g_dualSense.end()){(*it)->Release();g_dualSense.erase(it);}}
static void Initialize(){wchar_t sd[MAX_PATH]{};GetSystemDirectoryW(sd,MAX_PATH);std::wstring p(sd);p+=L"\\XInput1_4.dll";g_systemXinput=LoadLibraryW(p.c_str());if(g_systemXinput){g_getState=(PFN_XInputGetState)GetProcAddress(g_systemXinput,"XInputGetState");g_setState=(PFN_XInputSetState)GetProcAddress(g_systemXinput,"XInputSetState");g_getCapabilities=(PFN_XInputGetCapabilities)GetProcAddress(g_systemXinput,"XInputGetCapabilities");g_enable=(PFN_XInputEnable)GetProcAddress(g_systemXinput,"XInputEnable");g_getAudioDeviceIds=(PFN_XInputGetAudioDeviceIds)GetProcAddress(g_systemXinput,"XInputGetAudioDeviceIds");g_getBatteryInformation=(PFN_XInputGetBatteryInformation)GetProcAddress(g_systemXinput,"XInputGetBatteryInformation");g_getKeystroke=(PFN_XInputGetKeystroke)GetProcAddress(g_systemXinput,"XInputGetKeystroke");}LoadSettings();if(SUCCEEDED(GameInputCreate(&g_gameInput))&&g_gameInput)g_gameInput->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceAnyStatus,GameInputBlockingEnumeration,nullptr,OnDevice,&g_deviceCallback);}
static void EnsureInitialized(){std::call_once(g_initOnce,Initialize);}
static void ReloadSettingsIfChanged(){
    WIN32_FILE_ATTRIBUTE_DATA a{};
    const std::wstring p=ConfigPath();
    if(!GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a))return;
    if(a.ftLastWriteTime.dwLowDateTime!=g_configStamp.dwLowDateTime || a.ftLastWriteTime.dwHighDateTime!=g_configStamp.dwHighDateTime){
        LoadSettings();
        g_configStamp=a.ftLastWriteTime;
    }
}
static std::vector<IGameInputDevice*> DeviceSnapshot(){std::vector<IGameInputDevice*> c;std::lock_guard<std::mutex> l(g_deviceMutex);for(auto* d:g_dualSense){d->AddRef();c.push_back(d);}return c;}
static IGameInputDevice* DeviceForSlot(DWORD slot){
    if(slot>=XUSER_MAX_COUNT)return nullptr;
    // A DualSense can also be exposed by a Bluetooth/XInput shim. Prefer the
    // GameInput Sony device so DS5 mappings are not silently replaced by Xbox mappings.
    auto ds=DeviceSnapshot();
    if(slot>=ds.size()){for(auto* d:ds)d->Release();return nullptr;}
    auto* result=ds[slot];
    for(size_t i=0;i<ds.size();++i)if(i!=slot)ds[i]->Release();
    return result;
}
static SHORT Axis(float v){v=(std::max)(-1.0f,(std::min)(1.0f,v));return v<=-1.0f?(SHORT)-32768:(SHORT)(v*32767.0f);}
static bool HasMeaningfulDualSenseInput(XINPUT_STATE* s){
    if(!s)return false;
    constexpr SHORT leftDz=7849, rightDz=8689;
    // Filter each axis independently; a tiny orthogonal drift must not let a
    // single noisy axis bypass the stick deadzone and switch the game to pad.
    if(abs((int)s->Gamepad.sThumbLX)<leftDz)s->Gamepad.sThumbLX=0;
    if(abs((int)s->Gamepad.sThumbLY)<leftDz)s->Gamepad.sThumbLY=0;
    if(abs((int)s->Gamepad.sThumbRX)<rightDz)s->Gamepad.sThumbRX=0;
    if(abs((int)s->Gamepad.sThumbRY)<rightDz)s->Gamepad.sThumbRY=0;
    if(s->Gamepad.bLeftTrigger<20)s->Gamepad.bLeftTrigger=0;
    if(s->Gamepad.bRightTrigger<20)s->Gamepad.bRightTrigger=0;
    return s->Gamepad.wButtons!=0 || s->Gamepad.bLeftTrigger!=0 || s->Gamepad.bRightTrigger!=0 || s->Gamepad.sThumbLX!=0 || s->Gamepad.sThumbLY!=0 || s->Gamepad.sThumbRX!=0 || s->Gamepad.sThumbRY!=0;
}
static bool ReadDualSense(IGameInputDevice* dev,XINPUT_STATE* out){if(!g_gameInput||!dev||!out||!IsDualSenseInfo(dev->GetDeviceInfo()))return false;IGameInputReading* r=nullptr;if(FAILED(g_gameInput->GetCurrentReading(GameInputKindGamepad,dev,&r))||!r)return false;GameInputGamepadState p{};bool ok=r->GetGamepadState(&p);out->dwPacketNumber=(DWORD)r->GetSequenceNumber(GameInputKindGamepad);r->Release();if(!ok)return false;ZeroMemory(&out->Gamepad,sizeof(out->Gamepad));if(p.buttons&GameInputGamepadA)out->Gamepad.wButtons|=XINPUT_GAMEPAD_A;if(p.buttons&GameInputGamepadB)out->Gamepad.wButtons|=XINPUT_GAMEPAD_B;if(p.buttons&GameInputGamepadX)out->Gamepad.wButtons|=XINPUT_GAMEPAD_X;if(p.buttons&GameInputGamepadY)out->Gamepad.wButtons|=XINPUT_GAMEPAD_Y;if(p.buttons&GameInputGamepadMenu)out->Gamepad.wButtons|=XINPUT_GAMEPAD_START;if(p.buttons&GameInputGamepadView)out->Gamepad.wButtons|=XINPUT_GAMEPAD_BACK;if(p.buttons&GameInputGamepadDPadUp)out->Gamepad.wButtons|=XINPUT_GAMEPAD_DPAD_UP;if(p.buttons&GameInputGamepadDPadDown)out->Gamepad.wButtons|=XINPUT_GAMEPAD_DPAD_DOWN;if(p.buttons&GameInputGamepadDPadLeft)out->Gamepad.wButtons|=XINPUT_GAMEPAD_DPAD_LEFT;if(p.buttons&GameInputGamepadDPadRight)out->Gamepad.wButtons|=XINPUT_GAMEPAD_DPAD_RIGHT;if(p.buttons&GameInputGamepadLeftShoulder)out->Gamepad.wButtons|=XINPUT_GAMEPAD_LEFT_SHOULDER;if(p.buttons&GameInputGamepadRightShoulder)out->Gamepad.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;if(p.buttons&GameInputGamepadLeftThumbstick)out->Gamepad.wButtons|=XINPUT_GAMEPAD_LEFT_THUMB;if(p.buttons&GameInputGamepadRightThumbstick)out->Gamepad.wButtons|=XINPUT_GAMEPAD_RIGHT_THUMB;out->Gamepad.bLeftTrigger=(BYTE)((std::clamp)(p.leftTrigger,0.0f,1.0f)*255.0f+0.5f);out->Gamepad.bRightTrigger=(BYTE)((std::clamp)(p.rightTrigger,0.0f,1.0f)*255.0f+0.5f);out->Gamepad.sThumbLX=Axis(p.leftThumbstickX);out->Gamepad.sThumbLY=Axis(p.leftThumbstickY);out->Gamepad.sThumbRX=Axis(p.rightThumbstickX);out->Gamepad.sThumbRY=Axis(p.rightThumbstickY);return true;}
extern "C" DWORD WINAPI ModGetState(DWORD i,XINPUT_STATE* s){EnsureInitialized();ReloadSettingsIfChanged();if(!s||i>=XUSER_MAX_COUNT)return ERROR_BAD_ARGUMENTS;auto* d=DeviceForSlot(i);if(d){bool ok=ReadDualSense(d,s);d->Release();if(ok){HasMeaningfulDualSenseInput(s);/* deadzone only; idle pad must stay connected or UE drops the slot */MapState(s,g_ds5Settings,g_ds5Inputs,g_ds5Preset);return ERROR_SUCCESS;}}if(g_getState){DWORD r=g_getState(i,s);if(r==ERROR_SUCCESS){MapState(s,g_xboxSettings,g_xboxInputs,g_xboxPreset);return r;}if(r!=ERROR_DEVICE_NOT_CONNECTED)return r;}return ERROR_DEVICE_NOT_CONNECTED;}
extern "C" DWORD WINAPI ModSetState(DWORD i,XINPUT_VIBRATION* v){EnsureInitialized();if(!v||i>=XUSER_MAX_COUNT)return ERROR_BAD_ARGUMENTS;auto* d=DeviceForSlot(i);if(!d && g_setState){DWORD r=g_setState(i,v);if(r==ERROR_SUCCESS)return r;if(r!=ERROR_DEVICE_NOT_CONNECTED)return r;}if(!d)d=DeviceForSlot(i);if(!d)return ERROR_DEVICE_NOT_CONNECTED;GameInputRumbleParams p{};p.lowFrequency=(float)v->wLeftMotorSpeed/65535.0f;p.highFrequency=(float)v->wRightMotorSpeed/65535.0f;d->SetRumbleState(&p);d->Release();return ERROR_SUCCESS;}
extern "C" DWORD WINAPI ModGetCapabilities(DWORD i,DWORD f,XINPUT_CAPABILITIES* c){EnsureInitialized();if(!c||i>=XUSER_MAX_COUNT)return ERROR_BAD_ARGUMENTS;if(g_getCapabilities){DWORD r=g_getCapabilities(i,f,c);if(r==ERROR_SUCCESS)return r;if(r!=ERROR_DEVICE_NOT_CONNECTED)return r;}auto* d=DeviceForSlot(i);if(!d)return ERROR_DEVICE_NOT_CONNECTED;ZeroMemory(c,sizeof(*c));c->Type=XINPUT_DEVTYPE_GAMEPAD;c->SubType=XINPUT_DEVSUBTYPE_GAMEPAD;c->Gamepad.wButtons=0xF3FF;c->Gamepad.bLeftTrigger=c->Gamepad.bRightTrigger=255;c->Gamepad.sThumbLX=c->Gamepad.sThumbLY=c->Gamepad.sThumbRX=c->Gamepad.sThumbRY=32767;c->Vibration.wLeftMotorSpeed=c->Vibration.wRightMotorSpeed=65535;d->Release();return ERROR_SUCCESS;}
extern "C" void WINAPI ModEnable(BOOL e){EnsureInitialized();if(g_enable)g_enable(e);}extern "C" DWORD WINAPI ModGetAudioDeviceIds(DWORD i,LPWSTR r,UINT* rc,LPWSTR c,UINT* cc){EnsureInitialized();return g_getAudioDeviceIds?g_getAudioDeviceIds(i,r,rc,c,cc):ERROR_DEVICE_NOT_CONNECTED;}extern "C" DWORD WINAPI ModGetBatteryInformation(DWORD i,BYTE d,XINPUT_BATTERY_INFORMATION* b){EnsureInitialized();return g_getBatteryInformation?g_getBatteryInformation(i,d,b):ERROR_DEVICE_NOT_CONNECTED;}extern "C" DWORD WINAPI ModGetKeystroke(DWORD i,DWORD r,PXINPUT_KEYSTROKE k){EnsureInitialized();return g_getKeystroke?g_getKeystroke(i,r,k):ERROR_DEVICE_NOT_CONNECTED;}extern "C" DWORD WINAPI ModGetStateEx(DWORD i,XINPUT_STATE* s){return ModGetState(i,s);}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){g_module=h;DisableThreadLibraryCalls(h);}return TRUE;}




