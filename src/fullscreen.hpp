#pragma once
#include <windows.h>
struct Fullscreen {
    bool full=false;RECT saved{};LONG_PTR style=0;
    void toggle(HWND h){
        if(!full){
            GetWindowRect(h,&saved);style=GetWindowLongPtrW(h,GWL_STYLE);
            MONITORINFO info{};info.cbSize=sizeof(info);
            GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&info);
            auto r=info.rcMonitor;
            SetWindowLongPtrW(h,GWL_STYLE,(style&~WS_OVERLAPPEDWINDOW)|WS_POPUP);
            SetWindowPos(h,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
        }else{
            SetWindowLongPtrW(h,GWL_STYLE,style|(IsWindowVisible(h)?WS_VISIBLE:0));
            SetWindowPos(h,nullptr,saved.left,saved.top,saved.right-saved.left,saved.bottom-saved.top,SWP_NOZORDER|SWP_FRAMECHANGED);
        }
        full=!full;
    }
};
