#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <physicalmonitorenumerationapi.h>
#include <lowlevelmonitorconfigurationapi.h>
#include <shellapi.h>

#include <gdiplus.h>
#include <dwmapi.h>
#include <windowsx.h>
HWND win;
int level=-1;
NOTIFYICONDATA ni{};
UINT taskbar;
const wchar_t *run=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
wchar_t command[MAX_PATH+4];
const GUID brightness={0x8ffee2c6,0x2d01,0x46be,{0xad,0xb9,0x39,0x8a,0xdd,0xc5,0xb4,0xff}};
HPOWERNOTIFY listener;
bool follow=false;
int previous=-1,pending=-1;
const wchar_t *prefs=L"Software\\BrightLite";
bool transparent=false;
wchar_t helper[MAX_PATH]{};
HANDLE child=nullptr;
HWND ownedTray(){
 HWND h=FindWindow(L"TrayWindow",nullptr);
 if(!h)return nullptr;
 DWORD pid=0;GetWindowThreadProcessId(h,&pid);
 HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!p)return nullptr;
 wchar_t file[MAX_PATH];DWORD n=MAX_PATH;
 bool ours=QueryFullProcessImageName(p,0,file,&n)&&!lstrcmpi(file,helper);
 CloseHandle(p);return ours?h:nullptr;
}
bool setClear(bool on){
 HWND t=ownedTray();
 if(on&&!t){
  if(FindWindow(L"TrayWindow",nullptr))return false;
  STARTUPINFO si{};si.cb=sizeof si;
  PROCESS_INFORMATION pi{};
  if(!CreateProcess(helper,nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return false;
  CloseHandle(pi.hThread);
  if(child)CloseHandle(child);
  child=pi.hProcess;
  SetTimer(win,5,3000,nullptr);
 }else if(!on){
  KillTimer(win,5);
  if(!t&&child){
   for(int i=0;i<40&&!t&&WaitForSingleObject(child,50)==WAIT_TIMEOUT;i++)t=ownedTray();
  }
  if(t){
   if(!PostMessage(t,WM_CLOSE,0,0))return false;
   for(int i=0;i<60&&IsWindow(t);i++)Sleep(25);
   if(IsWindow(t))return false;
  }
  if(child){WaitForSingleObject(child,500);CloseHandle(child);child=nullptr;}
 }
 transparent=on;return true;
}
void saveClear(){
 DWORD val=transparent;
 RegSetKeyValue(HKEY_CURRENT_USER,prefs,L"ClearTaskbar",REG_DWORD,&val,sizeof val);
}
bool startup(){
 wchar_t buf[512]{}; DWORD n=sizeof buf;
 return !RegGetValue(HKEY_CURRENT_USER,run,L"BrightLite",RRF_RT_REG_SZ,nullptr,buf,&n)&&!lstrcmpi(buf,command);
}
void toggle(){
 HKEY k;
 bool off=startup();
 LONG e=RegCreateKeyEx(HKEY_CURRENT_USER,run,0,nullptr,0,KEY_SET_VALUE,nullptr,&k,nullptr);
 if(!e){
  e=off?RegDeleteValue(k,L"BrightLite"):RegSetValueEx(k,L"BrightLite",0,REG_SZ,(BYTE*)command,(lstrlen(command)+1)*sizeof(wchar_t));
  RegCloseKey(k);
 }
 if(e)MessageBox(win,L"无法更改登录启动设置",L"BrightLite",MB_ICONERROR);
}

#include <commdlg.h>
#include <algorithm>
#include <vector>
struct Monitor{
 wchar_t device[32],name[64],path[160];
 DISPLAYCONFIG_PATH_TARGET_INFO target;
 DEVMODE dm;
 bool hdr,canHdr,internal;
};
Monitor displays[32]{},cur{};
int countMon,page,source=-1,scene=-1,temp=-1;
bool modal=false,ready=false;
wchar_t key[256],note[96];
void say(const wchar_t*s){lstrcpyn(note,s,96);InvalidateRect(win,nullptr,FALSE);}
bool hdrInfo(Monitor &m){
 DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO_2 a{};
 a.header={DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO_2,sizeof a,m.target.adapterId,m.target.id};
 if(DisplayConfigGetDeviceInfo(&a.header))return false;
 m.canHdr=a.highDynamicRangeSupported;m.hdr=a.activeColorMode==DISPLAYCONFIG_ADVANCED_COLOR_MODE_HDR;
 return true;
}
bool scan(const wchar_t* want){
 UINT32 n=32,l=128;DISPLAYCONFIG_PATH_INFO paths[32];DISPLAYCONFIG_MODE_INFO modes[128];
 countMon=0;
 if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&n,paths,&l,modes,nullptr))return false;
 int pick=-1;
 for(UINT32 i=0;i<n;i++){
  auto t=paths[i].targetInfo;auto s=paths[i].sourceInfo;
  DISPLAYCONFIG_TARGET_DEVICE_NAME d{};d.header={DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof d,t.adapterId,t.id};
  DISPLAYCONFIG_SOURCE_DEVICE_NAME g{};g.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof g,s.adapterId,s.id};
  if(DisplayConfigGetDeviceInfo(&d.header)||DisplayConfigGetDeviceInfo(&g.header))continue;
  Monitor m{};m.target=t;
  m.internal=t.outputTechnology==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL||t.outputTechnology==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED||t.outputTechnology==DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS;
  lstrcpyn(m.device,g.viewGdiDeviceName,32);
  lstrcpyn(m.path,d.monitorDevicePath,160);
  if(!*m.path)lstrcpy(m.path,m.device);
  lstrcpyn(m.name,*d.monitorFriendlyDeviceName?d.monitorFriendlyDeviceName:m.internal?L"内置显示器":L"外接显示器",64);
  m.dm.dmSize=sizeof(DEVMODE);
  if(!EnumDisplaySettings(m.device,ENUM_CURRENT_SETTINGS,&m.dm))continue;
  hdrInfo(m);
  if(want&&*want&&!lstrcmpi(want,m.path))pick=countMon;
  displays[countMon++]=m;
 }
 if(!countMon)return false;
 if(pick<0&&want&&*want)return false;
 if(pick<0){pick=0;for(int i=0;i<countMon;i++)if(!displays[i].internal){pick=i;break;}}
 cur=displays[pick];
 unsigned hash=5381;for(auto c:cur.path)if(c)hash=hash*33+c;
 wsprintf(key,L"Software\\BrightLite\\Panel%08X",hash);
 return true;
}
bool matches(HMONITOR h){
 MONITORINFOEX m{};m.cbSize=sizeof m;
 return ready&&!cur.internal&&GetMonitorInfo(h,&m)&&!lstrcmpi(cur.device,m.szDevice);
}
struct Request {int target,delta,result=-1;BYTE code=0x10;};
BOOL CALLBACK probe(HMONITOR h,HDC,LPRECT,LPARAM p){
 auto &r=*(Request*)p;
 if(!matches(h))return TRUE;
 DWORD n=0;
 if(!GetNumberOfPhysicalMonitorsFromHMONITOR(h,&n)||!n)return TRUE;
 auto a=new PHYSICAL_MONITOR[n];
 bool found=false;
 if(GetPhysicalMonitorsFromHMONITOR(h,n,a)){
  for(DWORD i=0;i<n;i++){
   HANDLE m=a[i].hPhysicalMonitor;
   DWORD v=0,mx=0;
   if(r.code==0x60){
    if(GetVCPFeatureAndVCPFeatureReply(m,0x60,nullptr,&v,&mx)&&v&&v<=255){found=true;r.result=int(v);break;}
    continue;
   }
   if(!GetVCPFeatureAndVCPFeatureReply(m,0x10,nullptr,&v,&mx)||!mx||v>mx)continue;
   found=true;
   int pct=MulDiv(v,100,mx);
   if(r.target>=0||r.delta){
    int t=r.target>=0?r.target:pct+r.delta;
    pct=t<0?0:t>100?100:t;
    if(!SetVCPFeature(m,0x10,MulDiv(pct,mx,100)))break;
   }
   r.result=pct;break;
  }
  DestroyPhysicalMonitors(n,a);
 }
 delete[] a;
 return !found;
}
void showValue(int v){level=v;InvalidateRect(win,nullptr,FALSE);}

// A mode change can reset backlight several seconds after the link comes up.
// Timer 10 only runs during that window. Never carry a value across displays.
bool drag=false;
struct RateGuard {
 int saved=-1,stable=-1;
 bool returning=false;
 ULONGLONG until=0;
 wchar_t path[160]{};
} rate;
int sampleLevel(int target=-1){
 Request r{target,0};
 EnumDisplayMonitors(nullptr,nullptr,probe,(LPARAM)&r);
 return r.result;
}
void stopGuard(){
 KillTimer(win,10);rate.saved=-1;rate.returning=false;
}
void armGuard(int v){
 if(v<0||!ready||cur.internal)return;
 KillTimer(win,3);pending=-1;
 rate.saved=rate.stable=v;
 lstrcpy(rate.path,cur.path);
 rate.until=GetTickCount64()+8500;
 SetTimer(win,10,225,nullptr);
}

// The input may change without Windows detecting a topology change.
// Keep the local port and its last brightness separate from the other PC.
struct InputState {
 int home=-1,brightness=-1;
 bool away=false;
 int failures=0;
 ULONGLONG earliest=0;
} linkState;
int inputNow(){
 Request r{-1,0,-1,0x60};
 EnumDisplayMonitors(nullptr,nullptr,probe,(LPARAM)&r);
 return r.result;
}
void storeInput(){
 auto &s=linkState;
 if(s.home<=0||s.home>255||s.brightness<0||s.brightness>100)return;
 DWORD v=s.home|(s.brightness<<8)|(s.away?65536:0);
 RegSetKeyValue(HKEY_CURRENT_USER,key,L"ReturnBrightness",REG_DWORD,&v,sizeof v);
}
void rememberLocal(int v){
 if(v<0||linkState.away||linkState.brightness==v)return;
 linkState.brightness=v;storeInput();
}
void depart(){
 auto &s=linkState;
 if(s.home<1||s.away)return;
 if(rate.stable>=0)s.brightness=rate.stable;
 s.away=true;s.earliest=GetTickCount64()+1800;
 KillTimer(win,1);KillTimer(win,3);pending=-1;
 stopGuard();storeInput();SetTimer(win,11,1200,nullptr);
}
void updateInput(int port){
 auto &s=linkState;
 if(port<=0||port>255){
  if(++s.failures==3&&s.home>0)depart();
  return;
 }
 s.failures=0;
 if(s.home<1){
  s.home=port;s.brightness=rate.stable;storeInput();
 }
 if(port!=s.home){depart();return;}
 if(!s.away||GetTickCount64()<s.earliest)return;
 int v=sampleLevel();
 if(v<0)return;
 s.away=false;storeInput();
 SetTimer(win,11,3500,nullptr);
 if(s.brightness>=0){
  armGuard(s.brightness);rate.returning=true;
 }else{rate.stable=v;rememberLocal(v);}
}
void monitorInput(){
 KillTimer(win,11);linkState=InputState{};
 if(!ready||cur.internal)return;
 DWORD v=0,n=sizeof v;
 if(!RegGetValue(HKEY_CURRENT_USER,key,L"ReturnBrightness",RRF_RT_REG_DWORD,nullptr,&v,&n)
    &&(v&255)&&((v>>8)&255)<=100){
  linkState.home=v&255;linkState.brightness=(v>>8)&255;linkState.away=(v&65536)!=0;
  if(linkState.away)rate.stable=linkState.brightness;
 }
 SetTimer(win,11,linkState.away?1200:3500,nullptr);
 updateInput(inputNow());
}
void protectMode(){
 if(!ready||cur.internal)return;
 int v=rate.saved;
 for(int i=0;i<3&&v<0;i++){
  if(i)Sleep(80);
  v=sampleLevel();
 }
 armGuard(v>=0?v:rate.stable);
}
void checkLevel(){
 if(rate.saved<0||lstrcmpi(rate.path,cur.path)){stopGuard();return;}
 bool last=GetTickCount64()>=rate.until;
 if(!ready||drag||linkState.away){if(last)stopGuard();return;}
 int actual=sampleLevel();
 if(actual>=0&&actual!=rate.saved){
  // Only repair an unexpected jump to maximum. Respect changes via the OSD.
  if(actual==100||rate.returning){
   // Recheck immediately before writing, including during the delayed HDR reset.
   if(linkState.home<=0||inputNow()==linkState.home){
    sampleLevel(rate.saved);
    actual=sampleLevel();
   }
  }else if(actual!=0){rate.stable=actual;rememberLocal(actual);stopGuard();}
 }
 if(actual==rate.saved)rate.returning=false;
 if(actual>=0&&!drag)showValue(actual);
 if(last){
  if(actual!=rate.saved&&rate.saved>=0)say(L"请检查外屏亮度");
  stopGuard();
 }
}
void adjust(int target=-1,int delta=0){
 KillTimer(win,1);
 if(linkState.away){showValue(-1);return;}
 Request r{target,delta};
 EnumDisplayMonitors(nullptr,nullptr,probe,(LPARAM)&r);
 if(r.result>=0){
  if(target>=0||delta){
   if(rate.saved>=0)rate.saved=r.result;
   rate.stable=r.result;rememberLocal(r.result);
  }else if(rate.saved<0&&r.result!=100){rate.stable=r.result;rememberLocal(r.result);}
 }
 showValue(r.result);
 if(level<0&&!IsWindowVisible(win)){
  ni.uFlags=NIF_INFO;
  lstrcpy(ni.szInfoTitle,L"BrightLite");
  lstrcpy(ni.szInfo,L"无法调节亮度，请检查 DDC/CI。");
  Shell_NotifyIcon(NIM_MODIFY,&ni);
 }
}
void tray(){
 ni.cbSize=sizeof ni;ni.hWnd=win;ni.uID=1;
 ni.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE; ni.uCallbackMessage=WM_APP+1;
 lstrcpy(ni.szTip,L"BrightLite  |  左键调节 · 右键信号源");
 if(!Shell_NotifyIcon(NIM_ADD,&ni))SetTimer(win,2,3000,nullptr);
 else KillTimer(win,2);
}
int dpi=96,hover=0;
bool dark,automatic;
int scale(int n){return MulDiv(n,dpi,96);}
void theme(){
 DWORD light=1,n=4;
 RegGetValue(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"SystemUsesLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&n);
 dark=!light;
 BOOL d=dark;int corner=2;
 DwmSetWindowAttribute(win,20,&d,sizeof d);
 DwmSetWindowAttribute(win,33,&corner,sizeof corner);
 InvalidateRect(win,nullptr,FALSE);
}
struct Setting {BYTE code;const wchar_t* title;int v=-1,limit=0,initial=-1;};
Setting items[]={{0x12,L"对比度"},{0x87,L"锐度"},{0x16,L"红增益"},{0x18,L"绿增益"},{0x1a,L"蓝增益"}};
HANDLE screen=nullptr;
int active=-1,mode=-1;
const wchar_t *statusText=L"松开滑块后生效";
void leavePicture(){
 active=-1;
 if(screen)DestroyPhysicalMonitor(screen);
 screen=nullptr;
}
BOOL CALLBACK selectScreen(HMONITOR h,HDC,LPRECT,LPARAM){
 if(!matches(h))return TRUE;
 DWORD n=0;
 if(!GetNumberOfPhysicalMonitorsFromHMONITOR(h,&n)||!n)return TRUE;
 auto a=new PHYSICAL_MONITOR[n];
 if(GetPhysicalMonitorsFromHMONITOR(h,n,a)){
  for(DWORD i=0;i<n;i++){
   DWORD v,m;
   auto handle=a[i].hPhysicalMonitor;
   if(!screen&&GetVCPFeatureAndVCPFeatureReply(handle,16,nullptr,&v,&m)&&m&&v<=m)screen=handle;
   else DestroyPhysicalMonitor(handle);
  }
 }
 delete[] a;return !screen;
}
int preset(){
 DWORD v=0,m=0;
 return GetVCPFeatureAndVCPFeatureReply(screen,20,nullptr,&v,&m)?int(v):-1;
}
void readPicture(bool first){
 for(auto &s:items){
  DWORD v=0,m=0;
  s.v=-1;
  if(GetVCPFeatureAndVCPFeatureReply(screen,s.code,nullptr,&v,&m)&&m&&m<=65535&&v<=m){
   s.v=v;s.limit=m;
  }
  if(first)s.initial=s.v;
 }
 InvalidateRect(win,nullptr,FALSE);
}
void pictureSlide(int x,bool commit){
 auto &s=items[active];
 int v=MulDiv(x-104,s.limit,168);
 s.v=v<0?0:v>s.limit?s.limit:v;
 InvalidateRect(win,nullptr,FALSE);
 if(!commit)return;
 bool ok=SetVCPFeature(screen,s.code,s.v);
 active=-1;
 Sleep(75);readPicture(false);
 statusText=ok&&s.v>=0&&s.v==(v<0?0:v>s.limit?s.limit:v)?L"松开滑块后生效":L"写入未确认";
}
void undoPicture(){
 readPicture(false);
 for(auto &s:items)if(s.initial>=0&&s.v!=s.initial)SetVCPFeature(screen,s.code,s.initial);
 if(mode>=0&&preset()!=mode)SetVCPFeature(screen,20,mode);
 Sleep(120);readPicture(false);
 bool ok=mode<0||preset()==mode;
 for(auto &s:items)if(s.initial>=0&&s.v!=s.initial)ok=false;
 statusText=ok?L"已恢复":L"部分未恢复";
}

int getCode(int c){
 DWORD v=0,m=0;return screen&&GetVCPFeatureAndVCPFeatureReply(screen,c,nullptr,&v,&m)?int(v):-1;
}
void openHandle(){if(!screen)EnumDisplayMonitors(nullptr,nullptr,selectScreen,0);if(!screen&&ready&&!cur.internal){Sleep(65);EnumDisplayMonitors(nullptr,nullptr,selectScreen,0);}}
void getPicture(){readPicture(false);temp=preset();}
bool changeCode(int c,int v){
 if(!screen||v<0||!SetVCPFeature(screen,c,v))return false;
 Sleep(110);return getCode(c)==v;
}
struct Profile{int b=-1,t=-1,v[5]{};};
struct Settings{Profile slot[3];wchar_t app[3][MAX_PATH]{};int hour[2]{8,20},light[2]{60,20};bool scheduled=false;} cfg;
int running=-1,period=-1;
Profile backup;
const wchar_t* slots[]={L"配置一",L"配置二",L"配置三"};
void save(){
 if(RegSetKeyValue(HKEY_CURRENT_USER,key,L"Options1",REG_BINARY,&cfg,sizeof cfg))say(L"保存失败");
}
void watch(){
 KillTimer(win,8);
 bool apps=*cfg.app[0]||*cfg.app[1]||*cfg.app[2];
 if(ready&&(apps||cfg.scheduled))SetTimer(win,8,apps?2000:20000,nullptr);
}
Profile capture(){
 openHandle();Profile p;
 if(!screen)return p;
 adjust();getPicture();p.b=level;p.t=temp;
 for(int i=0;i<5;i++)p.v[i]=items[i].v;
 return p;
}
bool apply(const Profile &p){
 if(p.b<0)return false;
 openHandle();if(!screen)return false;
 if(p.t>=0&&preset()!=p.t)changeCode(20,p.t);
 readPicture(false);
 for(int i=0;i<5;i++){
  auto &s=items[i];
  if(p.v[i]>=0&&s.v>=0&&p.v[i]<=s.limit&&s.v!=p.v[i])SetVCPFeature(screen,s.code,p.v[i]);
 }
 adjust(p.b);Sleep(80);
 Profile now=capture();bool ok=now.b==p.b&&(p.t<0||p.t==now.t);
 for(int i=0;i<5;i++)if(p.v[i]>=0&&p.v[i]!=now.v[i])ok=false;
 return ok;
}
void resetAuto(){
 if(running>=0){apply(backup);running=-1;}
 period=-1;
}
int timeSlot(int h,int a,int b){return ((h-a+24)%24)<((h-b+24)%24)?0:1;}
void tick(){
 if(!ready||modal||IsWindowVisible(win)||linkState.away||rate.saved>=0)return;
 int next=-1;
 if(*cfg.app[0]||*cfg.app[1]||*cfg.app[2]){
  DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
  if(!pid||pid==GetCurrentProcessId())return;
  HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
  if(!p)return;
  wchar_t path[MAX_PATH];DWORD n=MAX_PATH;
  bool ok=QueryFullProcessImageName(p,0,path,&n);CloseHandle(p);
  if(!ok)return;
  for(int i=0;i<3;i++)if(!lstrcmpi(path,cfg.app[i])){next=i;break;}
 }
 if(next!=running){
  if(next<0)resetAuto();
  else{
   if(running<0)backup=capture();
   if(backup.b>=0){apply(cfg.slot[next]);running=next;}
  }
 }
 if(cfg.scheduled&&running<0){
  SYSTEMTIME st;GetLocalTime(&st);int k=timeSlot(st.wHour,cfg.hour[0],cfg.hour[1]);
  if(k!=period){adjust(cfg.light[k]);if(level>=0)period=k;}
 }
 leavePicture();
}
void loadDisplay(const wchar_t* path){
 stopGuard();rate.stable=-1;
 leavePicture();running=period=-1;
 ready=scan(path);
 if(ready&&!cur.internal)rate.stable=sampleLevel();
 monitorInput();
 cfg=Settings{};
 DWORD n=sizeof cfg;
 if(ready){
  Settings tmp{};
  if(!RegGetValue(HKEY_CURRENT_USER,key,L"Options1",RRF_RT_REG_BINARY,nullptr,&tmp,&n)&&n==sizeof tmp)cfg=tmp;
  for(auto &app:cfg.app)app[MAX_PATH-1]=0;
 }
 watch();
}
int menu(HMENU m){
 POINT pt;GetCursorPos(&pt);
 int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,win,nullptr);
 DestroyMenu(m);return id;
}
void add(HMENU m,int id,const wchar_t*s,bool check=false,bool enable=true){
 AppendMenu(m,(check?MF_CHECKED:0)|(enable?0:MF_GRAYED),id,s);
}
void subMenu(HMENU m,HMENU sub,const wchar_t*s){AppendMenu(m,MF_POPUP,(UINT_PTR)sub,s);}
bool ask(const wchar_t*s){return MessageBox(win,s,L"BrightLite",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;}
void profiles(){
 HMENU m=CreatePopupMenu();
 for(int i=0;i<3;i++){
  HMENU a=CreatePopupMenu();wchar_t buf[128];bool used=cfg.slot[i].b>=0;
  if(used)wsprintf(buf,L"%s   ·   亮度 %d%%",slots[i],cfg.slot[i].b);
  else wsprintf(buf,L"%s   ·   空",slots[i]);
  subMenu(m,a,buf);
  add(a,i*10+1,L"保存当前画面",false,screen&&running<0);
  add(a,i*10+2,L"应用配置",false,used&&screen&&running<0);
  add(a,i*10+3,L"绑定应用或游戏…",false,used);
  if(*cfg.app[i]){
   auto f=wcsrchr(cfg.app[i],L'\\');
   lstrcpy(buf,L"解除绑定：");lstrcpyn(buf+5,f?f+1:cfg.app[i],74);add(a,i*10+4,buf);
  }
  add(a,i*10+5,L"删除配置",false,used);
 }
 int id=menu(m);if(!id)return;
 int i=id/10;
 switch(id%10){
 case 1:{
  if(cfg.slot[i].b>=0&&!ask(L"覆盖已保存的画面配置？"))return;
  auto p=capture();if(p.b<0){say(L"无法读取画面参数");return;}
  cfg.slot[i]=p;say(L"已保存亮度、色温和画面参数");break;
 }
 case 2:say(apply(cfg.slot[i])?L"已应用配置":L"部分参数未生效");break;
 case 3:{
  wchar_t file[MAX_PATH]{};OPENFILENAME o{};o.lStructSize=sizeof o;o.hwndOwner=win;
  o.lpstrFilter=L"应用程序 (*.exe)\0*.exe\0";o.lpstrFile=file;o.nMaxFile=MAX_PATH;o.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
  if(!GetOpenFileName(&o))return;
  resetAuto();
  for(auto &app:cfg.app)if(!lstrcmpi(file,app))app[0]=0;
  lstrcpy(cfg.app[i],file);say(L"应用位于前台时自动切换");break;
 }
 case 4:resetAuto();cfg.app[i][0]=0;say(L"已解除绑定");break;
 case 5:if(!ask(L"删除该配置及应用绑定？"))return;
  resetAuto();cfg.slot[i]=Profile{};cfg.app[i][0]=0;say(L"已删除");break;
 }
 save();watch();
}
void schedule(){
 HMENU m=CreatePopupMenu();add(m,1,L"启用定时亮度",cfg.scheduled);
 for(int i=0;i<2;i++){
  wchar_t buf[80];HMENU a=CreatePopupMenu(),b=CreatePopupMenu();
  wsprintf(buf,L"时段 %d    %02d:00 开始",i+1,cfg.hour[i]);subMenu(m,a,buf);
  wsprintf(buf,L"时段 %d    亮度 %d%%",i+1,cfg.light[i]);subMenu(m,b,buf);
  for(int j=0;j<24;j++){wsprintf(buf,L"%02d:00",j);add(a,100+i*100+j,buf,j==cfg.hour[i],j!=cfg.hour[1-i]);}
  for(int j=0;j<=20;j++){wsprintf(buf,L"%d%%",5*j);add(b,300+i*100+j,buf,5*j==cfg.light[i]);}
 }
 int id=menu(m);if(!id)return;
 if(id==1)cfg.scheduled=!cfg.scheduled;
 else if(id<300)cfg.hour[id/100-1]=id%100;
 else cfg.light[id/100-3]=5*(id%100);
 period=-1;save();watch();say(cfg.scheduled?L"收起面板后按时段调节":L"定时亮度已关闭");
}

void CALLBACK timeout(HWND,UINT,UINT_PTR id,DWORD){
 HWND dlg=FindWindow(L"#32770",L"BrightLite · 保留显示设置？");
 if(dlg&&GetWindow(dlg,GW_OWNER)==win){PostMessage(dlg,WM_COMMAND,IDNO,0);KillTimer(nullptr,id);}
}
bool confirmMode(){
 auto t=SetTimer(nullptr,0,15000,timeout);
 if(!t)return false;
 bool ok=MessageBox(win,L"是否保留新设置？15 秒后自动还原。",L"BrightLite · 保留显示设置？",MB_YESNO|MB_DEFBUTTON2|MB_TOPMOST)==IDYES;
 KillTimer(nullptr,t);return ok;
}
void changeHdr(){
 if(!ready||!cur.canHdr)return;
 DISPLAYCONFIG_SET_HDR_STATE req{};req.header={DISPLAYCONFIG_DEVICE_INFO_SET_HDR_STATE,sizeof req,cur.target.adapterId,cur.target.id};
 bool old=cur.hdr;req.enableHdr=!old;
 if(DisplayConfigSetDeviceInfo(&req.header)){say(L"Windows 未接受 HDR 设置");return;}
 bool kept=confirmMode();
 if(!kept){req.enableHdr=old;DisplayConfigSetDeviceInfo(&req.header);}
 if(!hdrInfo(cur)||cur.hdr!=(kept?!old:old))say(L"请在系统设置中确认 HDR 状态");
}
const wchar_t *angles[]={L"横向",L"纵向",L"横向翻转",L"纵向翻转"};
void modes(int type){
 if(!ready)return;
 auto old=cur.dm,dm=old;
 HMENU menu1=CreatePopupMenu();
 std::vector<DEVMODE> list;
 if(type==2){
  for(int i=0;i<4;i++)add(menu1,i+1,angles[i],old.dmDisplayOrientation==DWORD(i));
 }else{
  for(int i=0;;i++){
   DEVMODE d{};d.dmSize=sizeof d;if(!EnumDisplaySettings(cur.device,i,&d))break;
   if(d.dmBitsPerPel!=old.dmBitsPerPel||d.dmDisplayOrientation!=old.dmDisplayOrientation||d.dmDisplayFlags&DM_INTERLACED)continue;
   if(!type&&(d.dmPelsWidth!=old.dmPelsWidth||d.dmPelsHeight!=old.dmPelsHeight))continue;
   auto it=std::find_if(list.begin(),list.end(),[&](const DEVMODE &a){return type?a.dmPelsWidth==d.dmPelsWidth&&a.dmPelsHeight==d.dmPelsHeight:a.dmDisplayFrequency==d.dmDisplayFrequency;});
   if(it==list.end())list.push_back(d);
   else if(d.dmDisplayFrequency==old.dmDisplayFrequency||(it->dmDisplayFrequency!=old.dmDisplayFrequency&&d.dmDisplayFrequency>it->dmDisplayFrequency))*it=d;
  }
  std::sort(list.begin(),list.end(),[&](auto&a,auto&b){return type?a.dmPelsWidth*a.dmPelsHeight>b.dmPelsWidth*b.dmPelsHeight:a.dmDisplayFrequency>b.dmDisplayFrequency;});
  int id=0;for(auto &d:list){
   wchar_t buf[80];if(type)wsprintf(buf,L"%d × %d    %d Hz",d.dmPelsWidth,d.dmPelsHeight,d.dmDisplayFrequency);
   else wsprintf(buf,L"%d Hz",d.dmDisplayFrequency);
   add(menu1,++id,buf,type?d.dmPelsWidth==old.dmPelsWidth&&d.dmPelsHeight==old.dmPelsHeight:d.dmDisplayFrequency==old.dmDisplayFrequency);
  }
  if(list.empty())add(menu1,0,L"没有可用模式",false,false);
 }
 int id=menu(menu1);if(!id)return;
 if(type==2){
  if((dm.dmDisplayOrientation^(id-1))&1)std::swap(dm.dmPelsWidth,dm.dmPelsHeight);
  dm.dmDisplayOrientation=id-1;
 }else dm=list[id-1];
 dm.dmFields=old.dmFields=DM_DISPLAYORIENTATION|DM_PELSWIDTH|DM_PELSHEIGHT|DM_DISPLAYFREQUENCY|DM_BITSPERPEL;
 auto set=[&](DEVMODE &d,DWORD flags){return ChangeDisplaySettingsEx(cur.device,&d,nullptr,flags,nullptr)==DISP_CHANGE_SUCCESSFUL;};
 if(!type&&dm.dmDisplayFrequency==old.dmDisplayFrequency)return;
 if(!set(dm,CDS_TEST)){say(L"Windows 不支持这个模式");return;}
 protectMode();
 if(!set(dm,0)){say(L"Windows 不支持这个模式");return;}
 int before=rate.saved;
 bool keep=confirmMode();
 if(before>=0)armGuard(before);
 if(!keep||!set(dm,CDS_UPDATEREGISTRY)){
  if(!set(old,0))MessageBox(win,L"还原失败，请打开 Windows 显示设置。",L"BrightLite",MB_ICONWARNING);
 }
}
const int codes[3][4]={{5,8,11,12},{17,18,15,16},{0,2,3,5}};
const wchar_t* labels[3][4]={{L"6500 K",L"9300 K",L"用户 1",L"用户 2"},{L"HDMI 1",L"HDMI 2",L"DP 1",L"DP 2"},{L"标准 · 00",L"模式 02",L"模式 03",L"模式 05"}};
const wchar_t* label(int k,int v){
 for(int i=0;i<4;i++)if(codes[k][i]==v)return labels[k][i];
 return v<0?L"不可用":L"其他";
}

void inputNotice(const wchar_t* text,bool quick){
 if(quick)MessageBox(win,text,L"BrightLite · 信号源",MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND);
 else say(text);
}
int inputIndex(int value){
 for(int i=0;i<4;i++)if(codes[1][i]==value)return i;
 return -1;
}
int inputMenu(bool quick){
 int current=-1;
 for(int i=0;i<3&&current<0;i++){
  if(i)Sleep(85);
  current=getCode(0x60);
 }
 source=current;
 DWORD n=0;char caps[8192]{};
 if(!screen||current<0||!GetCapabilitiesStringLength(screen,&n)||!n||n>=sizeof caps||
    !CapabilitiesRequestAndCapabilitiesReply(screen,caps,n)){
  inputNotice(L"无法读取输入源，请确认外屏已选中且 DDC/CI 已开启。",quick);return 0;
 }
 CharUpperBuffA(caps,lstrlenA(caps));
 bool has[4]{};const char *p=strstr(caps,"60(");
 if(p)for(p+=3;*p&&*p!=')';){
  if(*p==' '||*p=='\t'){++p;continue;}
  char *end;int i=inputIndex(strtol(p,&end,16));if(p==end)break;
  if(i>=0)has[i]=true;
  p=end;
 }
 int here=inputIndex(current);
 DWORD pair=0,sz=sizeof pair;
 RegGetValue(HKEY_CURRENT_USER,key,L"InputPair",RRF_RT_REG_DWORD,nullptr,&pair,&sz);
 int a=inputIndex(pair&255),b=inputIndex((pair>>8)&255);
 int other=here==a?b:here==b?a:-1;
 HMENU m=CreatePopupMenu();wchar_t title[180]{};
 wsprintf(title,L"%s    ·    当前 %s",cur.name,label(1,current));
 add(m,0,title,false,false);
 if(other>=0&&here>=0&&has[other]){
  wsprintf(title,L"切到另一台电脑    %s",labels[1][other]);
  add(m,1+other,title);
 }
 AppendMenu(m,MF_SEPARATOR,0,nullptr);
 HMENU bind=CreatePopupMenu();int count=0;
 for(int i=0;i<4;i++)if(has[i]){
  add(m,11+i,labels[1][i],here==i,here!=i);
  if(i!=here){add(bind,21+i,labels[1][i],other==i);count++;}
 }
 if(!count)add(m,0,L"没有其他已报告的端口",false,false);
 AppendMenu(m,MF_SEPARATOR,0,nullptr);
 if(here>=0&&count)subMenu(m,bind,L"设置另一台电脑的接口");
 else DestroyMenu(bind);
 if(pair)add(m,30,L"清除双机配对");
 if(quick)add(m,31,L"打开控制面板");
 int id=menu(m);
 if(!id||id==31)return id;
 if(id==30||id>=21){
  DWORD v=id==30?0:DWORD(current|(codes[1][id-21]<<8));
  if(RegSetKeyValue(HKEY_CURRENT_USER,key,L"InputPair",REG_DWORD,&v,sizeof v))
   inputNotice(L"无法保存接口设置",quick);
  else if(!quick)say(v?L"已配对，右键托盘即可切换":L"已清除配对");
  return 0;
 }
 int i=(id-1)%10;
 if(i>=4||!has[i]||i==here)return 0;
 wsprintf(title,L"将 %s 从 %s 切到 %s？\n\n请确认目标电脑已连接并开机。切换后本机可能无法控制显示器，可用另一台电脑或显示器按键切回。",cur.name,label(1,current),labels[1][i]);
 if(!ask(title))return 0;
 if(getCode(0x60)!=current){inputNotice(L"输入状态已变化或无法读取，请重新选择。",quick);return 0;}
 bool leaving=!linkState.away&&(linkState.home<1||current==linkState.home);
 if(leaving){
  int v=rate.saved>=0?rate.saved:sampleLevel();
  linkState.home=current;
  if(v>=0)rate.stable=v;
 }
 stopGuard();KillTimer(win,1);KillTimer(win,3);pending=-1;
 if(!SetVCPFeature(screen,0x60,codes[1][i]))inputNotice(L"显示器未接受切换请求。",quick);
 else{
  if(leaving)depart();else SetTimer(win,11,1200,nullptr);
  source=-1;
  if(!quick)say(L"已发送切换请求，重新读取可确认");
 }
 return 0;
}

void hardware(int k){
 if(k==1){inputMenu(false);return;}
 if(!screen)return;
 int code=k==0?20:220,old=getCode(code);
 if(old<0)return;
 // Offer only values advertised by the connected monitor.
 DWORD n=0;char buf[8192]{};
 if(!GetCapabilitiesStringLength(screen,&n)||n>=sizeof buf||!CapabilitiesRequestAndCapabilitiesReply(screen,buf,n)){say(L"无法读取可用选项");return;}
 CharUpperBuffA(buf,lstrlenA(buf));
 const char *start=strstr(buf,k==0?"14(":"DC(");
 if(!start){say(L"显示器未报告可用选项");return;}
 HMENU a=CreatePopupMenu();
 for(const char *s=start+3;*s&&*s!=')';){
  if(*s==' '){s++;continue;}
  char *end;int v=strtol(s,&end,16);if(s==end)break;s=end;
  for(int i=0;i<4;i++)if(v==codes[k][i])add(a,i+1,labels[k][i],v==old);
 }
 if(k==0&&items[2].v>=0&&items[3].v>=0&&items[4].v>=0){
  AppendMenu(a,MF_SEPARATOR,0,nullptr);
  add(a,10,L"偏暖 · RGB 相对调整");
  add(a,11,L"偏冷 · RGB 相对调整");
  add(a,12,L"恢复进入页面时的 RGB");
 }
 if(!GetMenuItemCount(a))add(a,0,L"无匹配选项",false,false);
 int id=menu(a);if(!id)return;
 if(id>=10){
  int values[3];bool ok=true;
  for(int i=0;i<3;i++){
   auto &s=items[i+2];
   if(s.initial<0){say(L"请重新进入画面页");return;}
   int pct=id==12?100:i==1?96:(i==0)==(id==10)?100:84;
   values[i]=MulDiv(s.initial,pct,100);
   if(values[i]!=s.v)SetVCPFeature(screen,s.code,values[i]);
  }
  Sleep(100);getPicture();
  for(int i=0;i<3;i++)if(items[i+2].v!=values[i])ok=false;
  say(ok?L"RGB 已调整，非校准色温":L"部分通道未生效");return;
 }
 if(old==codes[k][id-1])return;
 {
  bool ok=changeCode(code,codes[k][id-1]);
  say(ok?L"已读取新设置":L"无法确认写入，请检查显示器");
  if(k==0)getPicture();else scene=getCode(code);
 }
}




void draw(HDC out){
 using namespace Gdiplus;
 RECT rc;GetClientRect(win,&rc);
 HDC dc=CreateCompatibleDC(out);
 HBITMAP bmp=CreateCompatibleBitmap(out,rc.right,rc.bottom);
 auto old=SelectObject(dc,bmp);
 {
 Graphics g(dc);g.ScaleTransform(dpi/96.f,dpi/96.f);
 g.SetSmoothingMode(SmoothingModeAntiAlias);
 Color bg(dark?0xff282828:0xfff3f3f3),card(dark?0xff343434:0xfffdfdfd),ink(dark?0xfffafafa:0xff202020),sub(dark?0xffc8c8c8:0xff555555),accent(dark?0xff60cdff:0xff0067c0),line(dark?0xff494949:0xffe4e4e4);
 g.Clear(bg);
 auto box=[&](float x,float y,float w,float h,float r,Color color){
  GraphicsPath p;float d=2*r;
  p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
  p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
  SolidBrush b(color);g.FillPath(&b,&p);
 };
 auto dot=[&](float x,float y,float r,Color c){SolidBrush b(c);g.FillEllipse(&b,x-r,y-r,r*2,r*2);};
 auto text=[&](const wchar_t* s,int x,int y,int w,int sz,Color c,int align=0,bool icon=false,bool bold=false){
  Font f(icon?L"Segoe Fluent Icons":L"Microsoft YaHei UI",float(sz),bold?FontStyleBold:FontStyleRegular,UnitPixel);
  SolidBrush b(c);StringFormat fmt;fmt.SetLineAlignment(StringAlignmentCenter);fmt.SetAlignment((StringAlignment)align);
  g.DrawString(s,-1,&f,RectF(float(x),float(y-16),float(w),32),&fmt,&b);
 };
 g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

 auto txt=[&](const wchar_t*s,int x,int y,int w,Color color){text(s,x,y,w,14,color);};
 wchar_t b[160];
 text(L"\xE7F4",16,28,26,19,accent,1,true);
 text(ready?cur.name:L"选择显示器",48,28,215,16,ink,0,false,true);
 text(L"切换  ⌄",246,28,93,13,accent,2);
 const wchar_t* tabs[]={L"基础控制",L"画面调节",L"显示设置",L"个性化"};
 box(14,55,332,39,9,line);
 for(int i=0;i<4;i++){
  int x=16+i*82;
  if(page==i||hover==20+i)box(x,57,82,35,7,page==i?card:bg);
  text(tabs[i],x,74,82,13,page==i?accent:ink,1);
 }
 box(14,107,332,276,10,card);
 for(int i=0;i<6;i++){
  if(hover==30+i)box(16,108+i*46,328,44,7,line);
  if(i)box(29,107+i*46,302,1,.5,line);
 }
 auto row=[&](int i,const wchar_t*s,const wchar_t*v){
  int y=130+i*46;txt(s,26,y,138,ink);
  text(v,158,y,174,13,sub,2);
 };
 auto sw=[&](int i,const wchar_t*s,bool on,bool available=true){
  if(!available){row(i,s,L"不可用");return;}
  int y=130+i*46;txt(s,26,y,230,ink);
  box(290,y-10,40,20,10,on?accent:sub);
  if(!on)box(291,y-9,38,18,9,card);
  dot(on?320:300,y,6,on?bg:sub);
 };
 auto slider=[&](int i,const wchar_t*s,int v,int mx,Color c){
  if(v<0||mx<=0){row(i,s,L"不可用");return;}
  int y=130+i*46;
  txt(s,26,y,68,ink);float x=104+168.f*v/mx;
  box(104,y-2,168,4,2,Color(dark?0xff878787:0xffa1a1a1));
  if(x>=108)box(104,y-2,x-104,4,2,c);
  dot(x,y+1,11,line);dot(x,y,10,card);dot(x,y,hover==30+i?8:6,c);
  wsprintf(b,page?L"%d":L"%d%%",v);text(b,282,y,52,13,ink,2);
 };
 if(!page){
  slider(0,L"亮度",level,100,accent);
  sw(1,L"HDR",cur.hdr,ready&&cur.canHdr);
  wsprintf(b,L"%d Hz   ›",cur.dm.dmDisplayFrequency);row(2,L"刷新率",ready?b:L"—");
  sw(3,L"跟随系统亮度",follow,listener&&screen);
  row(4,L"画面配置",running>=0?slots[running]:L"保存或应用   ›");
  row(5,L"系统显示设置",L"打开   ↗");
 }else if(page==1){
  for(int i=0;i<5;i++)slider(i,items[i].title,screen?items[i].v:-1,items[i].limit,i<2?accent:Color(i==2?0xffee7277:i==3?0xff40bc85:0xff609ff5));
  row(5,L"色温与色调",label(0,temp));
 }else if(page==2){
  wsprintf(b,L"%d × %d   ›",cur.dm.dmPelsWidth,cur.dm.dmPelsHeight);row(0,L"分辨率",ready?b:L"—");
  row(1,L"方向",ready?angles[cur.dm.dmDisplayOrientation%4]:L"—");
  row(2,L"信号源切换",label(1,source));
  if(scene>=0)wsprintf(b,L"模式 %02X   ›",scene);
  row(3,L"显示器模式",scene>=0?b:L"不可用");
  row(4,L"多显示器",L"投影方式   ›");
  row(5,L"高级显示",L"打开   ↗");
 }else{
  row(0,L"配置与应用绑定",L"管理   ›");
  wsprintf(b,L"%02d:00  /  %02d:00   ›",cfg.hour[0],cfg.hour[1]);
  row(1,L"定时亮度",cfg.scheduled?b:L"关闭   ›");
  sw(2,L"任务栏透明",transparent);
  sw(3,L"开机自启",automatic);
  row(4,L"重新检测显示器",L"刷新   ›");
  row(5,L"退出 BrightLite",L"退出");
 }
 text(*note?note:page==1?statusText:L"BrightLite",16,407,242,12,sub);
 text(page==1?L"撤销调整":L"重新读取",254,407,90,13,accent,2);
 }
 BitBlt(out,0,0,rc.right,rc.bottom,dc,0,0,SRCCOPY);
 SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}

void refreshPage(bool initial=true){
 openHandle();source=scene=temp=-1;
 if(page==1&&screen){
  temp=preset();if(initial)mode=temp;readPicture(initial);statusText=L"松开滑块后生效";
 }
 if(page==2&&screen){source=getCode(96);scene=getCode(220);}
 if(page==0){
  if(ready){hdrInfo(cur);EnumDisplaySettings(cur.device,ENUM_CURRENT_SETTINGS,&cur.dm);}
  if(screen)adjust();else level=-1;
 }
 if(!ready)say(L"显示器已断开，请点击切换");else if(linkState.away&&page!=3)say(L"等待显示器切回本机接口");else if(!screen&&page!=3)say(cur.internal?L"内屏亮度请使用系统滑块":L"未检测到 DDC/CI");
 InvalidateRect(win,nullptr,FALSE);
}
void monitorMenu(){
 if(!ready)loadDisplay(nullptr);
 HMENU m=CreatePopupMenu();
 for(int i=0;i<countMon;i++){
  wchar_t s[130];wsprintf(s,L"%d   %s   %d × %d",i+1,displays[i].name,displays[i].dm.dmPelsWidth,displays[i].dm.dmPelsHeight);
  add(m,i+1,s,!lstrcmpi(displays[i].path,cur.path));
 }
 int id=menu(m);if(!id)return;
 wchar_t p[160];lstrcpy(p,displays[id-1].path);
 resetAuto();loadDisplay(p);
 if(ready)RegSetKeyValue(HKEY_CURRENT_USER,prefs,L"Selected",REG_SZ,p,(lstrlen(p)+1)*sizeof(wchar_t));
 page=0;refreshPage();
}
void project(){
 HMENU m=CreatePopupMenu();
 const wchar_t* names[]={L"仅电脑屏幕",L"复制",L"扩展",L"仅第二屏幕"};
 const wchar_t* args[]={L"/internal",L"/clone",L"/extend",L"/external"};
 for(int i=0;i<4;i++)add(m,i+1,names[i]);
 int id=menu(m);
 if(id&&ask(L"切换投影方式可能关闭部分屏幕。可按 Win + P 切回。继续？")){
  wchar_t exe[MAX_PATH];GetSystemDirectory(exe,MAX_PATH);lstrcat(exe,L"\\DisplaySwitch.exe");
  ShellExecute(win,L"open",exe,args[id-1],nullptr,SW_SHOW);
 }
}
int hit(int x,int y){
 if(x<14||x>=346)return 0;
 if(y<50)return 1;
 if(y>=55&&y<94)return 20+(x-14)*4/332;
 if(y>=107&&y<383)return 30+(y-107)/46;
 if(y>=389&&x>=244)return 40;
 return 0;
}
void click(int id){
 modal=true;say(L"");
 if(id==1)monitorMenu();
 else if(id>=20&&id<=23){
  if(page!=id-20||!screen){page=id-20;refreshPage();}
 }else if(id==40){
  if(page==1&&screen){undoPicture();temp=preset();}
  else refreshPage();
 }else if(id>=30&&id<36){
  int i=id-30;
  if(!page){
   if(i==1)changeHdr();
   if(i==2)modes(0);
   if(i==3&&screen&&listener){
    DWORD v=!follow;
    if(!RegSetKeyValue(HKEY_CURRENT_USER,prefs,L"Follow",REG_DWORD,&v,sizeof v)){follow=v;KillTimer(win,3);}
   }
   if(i==4)profiles();
   if(i==5)ShellExecute(win,L"open",L"ms-settings:display",nullptr,nullptr,SW_SHOW);
  }else if(page==1){
   if(i==5)hardware(0);
  }else if(page==2){
   if(i<2)modes(i+1);
   if(i==2||i==3)hardware(i-1);
   if(i==4)project();
   if(i==5)ShellExecute(win,L"open",L"ms-settings:display-advanced",nullptr,nullptr,SW_SHOW);
  }else{
   if(i==0)profiles();
   if(i==1){if(screen)schedule();else say(L"请选择 DDC/CI 外接屏");}
   if(i==2){if(setClear(!transparent))saveClear();else say(L"请检查 Taskbar 文件夹");}
   if(i==3){toggle();automatic=startup();}
   if(i==4){resetAuto();wchar_t old[160];lstrcpy(old,cur.path);loadDisplay(old);if(!ready)loadDisplay(nullptr);refreshPage();say(L"已重新检测");}
   if(i==5){resetAuto();DestroyWindow(win);return;}
  }
 }
 modal=false;InvalidateRect(win,nullptr,FALSE);
}
void slide(int x){
 int v=MulDiv(x-104,100,168);showValue(v<0?0:v>100?100:v);
 SetTimer(win,1,90,nullptr);
}
void popup(){
 leavePicture();
 POINT p;GetCursorPos(&p);
 MONITORINFO mi{};mi.cbSize=sizeof mi;
 GetMonitorInfo(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
 RECT a=mi.rcWork;
 dpi=GetDpiForSystem();theme();automatic=startup();hover=0;
 int w=scale(360),h=scale(430);
 int x=p.x-w/2,y=p.y-h-12;
 if(x+w>a.right)x=a.right-w;
 if(x<a.left)x=a.left;
 if(y+h>a.bottom)y=a.bottom-h;
 if(y<a.top)y=a.top;
 page=0;say(L"");refreshPage();
 SetWindowPos(win,HWND_TOPMOST,x,y,w,h,SWP_SHOWWINDOW);
 SetForegroundWindow(win);SetFocus(win);
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg==taskbar){tray();return 0;}
 switch(msg){
 case WM_APP+1:
  if(modal)return 0;
  if(l==WM_LBUTTONUP)popup();
  if(l==WM_RBUTTONUP){
   modal=true;ShowWindow(h,SW_HIDE);SetForegroundWindow(h);
   leavePicture();openHandle();
   int id=inputMenu(true);
   leavePicture();modal=false;PostMessage(h,WM_NULL,0,0);
   if(id==31)popup();
  }
  return 0;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);draw(dc);EndPaint(h,&ps);return 0;}
 case WM_PRINTCLIENT:draw((HDC)w);return 0;
 case WM_SETTINGCHANGE:if(win)theme();return 0;
 case WM_MOUSELEAVE:hover=0;InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_CAPTURECHANGED:if(active>=0&&screen){active=-1;readPicture(false);}drag=false;InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:{
  int x=MulDiv(GET_X_LPARAM(l),96,dpi),y=MulDiv(GET_Y_LPARAM(l),96,dpi);
  int id=hit(x,y);
  if(hover!=id){hover=id;InvalidateRect(h,nullptr,FALSE);}
  SetCursor(LoadCursor(nullptr,id?IDC_HAND:IDC_ARROW));
  if(msg==WM_MOUSEMOVE){
   TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);
   if(active>=0)pictureSlide(x,false);else if(drag)slide(x);
  }else if(msg==WM_LBUTTONUP){
   if(active>=0){pictureSlide(x,true);ReleaseCapture();}
   else if(drag){slide(x);ReleaseCapture();}
  }else if(!page&&id==30&&level>=0&&x>=92&&x<=286){drag=true;SetCapture(h);slide(x);}
  else if(page==1&&id>=30&&id<=34&&screen&&items[id-30].v>=0&&x>=92&&x<=286){
   active=id-30;say(L"");SetCapture(h);pictureSlide(x,false);
  }else if(id)click(id);
  if(msg!=WM_MOUSEMOVE)InvalidateRect(h,nullptr,FALSE);
  return 0;
 }
 case WM_DISPLAYCHANGE:{
  KillTimer(h,1);
  DEVMODE current{};current.dmSize=sizeof current;
  if(!linkState.away&&rate.saved>=0)armGuard(rate.saved);
  else if(!linkState.away&&ready&&EnumDisplaySettings(cur.device,ENUM_CURRENT_SETTINGS,&current)&&
    current.dmDisplayFrequency!=cur.dm.dmDisplayFrequency)armGuard(rate.stable);
  SetTimer(h,9,700,nullptr);return 0;
 }
 case WM_SHOWWINDOW:if(!w)leavePicture();break;
 case WM_KEYDOWN:if(!page&&level>=0&&(w==VK_LEFT||w==VK_RIGHT))adjust(-1,w==VK_LEFT?-1:1);return 0;
 case WM_POWERBROADCAST:
  if(w==PBT_POWERSETTINGCHANGE&&l){
   auto info=(POWERBROADCAST_SETTING*)l;
   if(IsEqualGUID(info->PowerSetting,brightness)&&info->DataLength>=1){
    int v=info->Data[0];
    if(v<=100){
     if(!linkState.away&&rate.saved<0&&follow&&previous>=0&&v!=previous){pending=v;SetTimer(h,3,150,nullptr);}
     previous=v;
    }
   }
  }
  return TRUE;
 case WM_TIMER:
 if(w==11){
  if(!ready&&linkState.away&&!modal){
   wchar_t path[160];lstrcpy(path,cur.path);
   if(scan(path)){ready=true;watch();}
  }
  if(!modal&&!drag&&active<0&&ready&&!cur.internal){
   bool wasAway=linkState.away;
   updateInput(inputNow());
   if(wasAway!=linkState.away&&IsWindowVisible(h)){say(L"");refreshPage();}
   if(rate.returning)checkLevel();
  }
  return 0;
 }
 if(w==10){checkLevel();return 0;}
 if(w==8){tick();return 0;}
 if(w==9){
  if(modal)return 0;
  KillTimer(h,9);
  wchar_t path[160];lstrcpy(path,cur.path);
  if(scan(path)){
   ready=true;leavePicture();watch();
   if(!cur.internal)updateInput(inputNow());
  }
  else{depart();ready=false;leavePicture();watch();}
  if(IsWindowVisible(h))refreshPage();
  return 0;
 }
 if(w==5){
  KillTimer(h,5);
  if(child&&WaitForSingleObject(child,0)==WAIT_OBJECT_0&&!ownedTray()){
   transparent=false;InvalidateRect(h,nullptr,FALSE);
  }
  return 0;
 }if(w==3){KillTimer(h,3);if(rate.saved<0&&pending>=0&&follow&&ready&&!cur.internal&&running<0)adjust(pending);return 0;}if(w==1)adjust(level);else if(w==2)tray();return 0;
 case WM_ACTIVATE:if(!modal&&LOWORD(w)==WA_INACTIVE)ShowWindow(h,SW_HIDE);return 0;
 case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
 case WM_DESTROY:leavePicture();if(transparent)setClear(false);if(listener)UnregisterPowerSettingNotification(listener);Shell_NotifyIcon(NIM_DELETE,&ni);PostQuitMessage(0);return 0;
 }
 return DefWindowProc(h,msg,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int){
 CreateMutex(nullptr,FALSE,L"Local\\BrightLite.V1");
 if(GetLastError()==ERROR_ALREADY_EXISTS){
  HWND other=FindWindow(L"BrightLiteWin",nullptr);
  if(other)PostMessage(other,WM_APP+1,0,WM_LBUTTONUP);
  return 0;
 }
 SetProcessDPIAware();
 Gdiplus::GdiplusStartupInput gi;ULONG_PTR token;
 if(Gdiplus::GdiplusStartup(&token,&gi,nullptr))return 1;
 wchar_t path[MAX_PATH]{};
 GetModuleFileName(nullptr,path,MAX_PATH);
 wsprintf(command,L"\"%s\"",path);
 taskbar=RegisterWindowMessage(L"TaskbarCreated");
 InitCommonControls();
 WNDCLASS c{};c.hInstance=inst;c.lpfnWndProc=proc;c.lpszClassName=L"BrightLiteWin";
 c.style=CS_DROPSHADOW;c.hCursor=LoadCursor(nullptr,IDC_ARROW);
 RegisterClass(&c);
 win=CreateWindowEx(WS_EX_TOOLWINDOW,c.lpszClassName,L"BrightLite",WS_POPUP,0,0,0,0,nullptr,nullptr,inst,nullptr);
 theme();
 HDC dc=GetDC(nullptr),mem=CreateCompatibleDC(dc);
 HBITMAP color=CreateCompatibleBitmap(dc,32,32),mask=CreateBitmap(32,32,1,1,nullptr);
 auto old=SelectObject(mem,color);PatBlt(mem,0,0,32,32,BLACKNESS);
 SelectObject(mem,GetStockObject(NULL_PEN));
 auto brush=CreateSolidBrush(RGB(255,181,21));SelectObject(mem,brush);
 Ellipse(mem,1,1,32,32);SelectObject(mem,GetStockObject(BLACK_BRUSH));Ellipse(mem,8,8,25,25);
 SelectObject(mem,mask);PatBlt(mem,0,0,32,32,WHITENESS);Ellipse(mem,1,1,32,32);
 SelectObject(mem,old);DeleteDC(mem);ReleaseDC(nullptr,dc);
 ICONINFO icon{TRUE,0,0,mask,color};ni.hIcon=CreateIconIndirect(&icon);
 DeleteObject(brush);DeleteObject(color);DeleteObject(mask);
 tray();
 DWORD value=0,size=sizeof value;
 if(!RegGetValue(HKEY_CURRENT_USER,prefs,L"Follow",RRF_RT_REG_DWORD,nullptr,&value,&size))follow=value!=0;
 listener=RegisterPowerSettingNotification(win,&brightness,DEVICE_NOTIFY_WINDOW_HANDLE);
 lstrcpyn(helper,path,MAX_PATH);
 wchar_t *slash=wcsrchr(helper,L'\\');
 if(slash&&slash-helper<MAX_PATH-32){
  lstrcpy(slash,L"\\Taskbar\\TranslucentTB.exe");
  if(!RegGetValue(HKEY_CURRENT_USER,prefs,L"ClearTaskbar",RRF_RT_REG_DWORD,nullptr,&value,&size)&&value)setClear(true);
 }
 wchar_t pathSel[160]{};size=sizeof pathSel;
 RegGetValue(HKEY_CURRENT_USER,prefs,L"Selected",RRF_RT_REG_SZ,nullptr,pathSel,&size);
 loadDisplay(pathSel);if(!ready)loadDisplay(nullptr);
 MSG msg;
 while(GetMessage(&msg,nullptr,0,0)>0){
  if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE)ShowWindow(win,SW_HIDE);
  TranslateMessage(&msg);DispatchMessage(&msg);
 }
 Gdiplus::GdiplusShutdown(token);
 return 0;
}














