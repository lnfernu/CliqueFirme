#include <dwmapi.h>
#include <uxtheme.h>

enum {TITLE=210,HINT=211};
static HFONT bodyFont,titleFont;
static COLORREF canvas,surface,ink,secondary,field,accent,onAccent;
static int contrastMode,themeReady;
static const unsigned short linearChannel[256]={
0,3,6,9,12,15,18,21,24,27,30,33,37,40,44,48,
52,56,60,65,70,75,80,86,91,97,103,110,116,123,130,137,
144,152,160,168,176,185,194,203,212,222,232,242,252,262,273,284,
296,307,319,331,343,356,369,382,395,409,423,437,452,467,482,497,
513,529,545,561,578,595,612,630,648,666,685,704,723,742,762,782,
802,823,844,865,887,908,931,953,976,999,1022,1046,1070,1095,1119,1144,
1170,1195,1221,1248,1274,1301,1329,1356,1384,1413,1441,1470,1500,1529,1559,1590,
1620,1651,1683,1714,1746,1779,1812,1845,1878,1912,1946,1981,2016,2051,2086,2122,
2159,2195,2232,2270,2307,2346,2384,2423,2462,2502,2542,2582,2623,2664,2705,2747,
2789,2831,2874,2918,2961,3005,3050,3095,3140,3185,3231,3278,3325,3372,3419,3467,
3515,3564,3613,3663,3712,3763,3813,3864,3916,3968,4020,4072,4125,4179,4233,4287,
4342,4397,4452,4508,4564,4621,4678,4735,4793,4851,4910,4969,5029,5089,5149,5210,
5271,5333,5395,5457,5520,5583,5647,5711,5776,5841,5906,5972,6038,6105,6172,6240,
6308,6376,6445,6514,6584,6654,6724,6795,6867,6939,7011,7084,7157,7231,7305,7379,
7454,7529,7605,7682,7758,7835,7913,7991,8070,8148,8228,8308,8388,8469,8550,8632,
8714,8796,8879,8963,9047,9131,9216,9301,9387,9473,9560,9647,9734,9823,9911,10000
};

/* DC_BRUSH is owned by Windows. Acquire the color for the current DC only. */
static HBRUSH brush(HDC dc,COLORREF color){
    SetDCBrushColor(dc,color);return (HBRUSH)GetStockObject(DC_BRUSH);
}
static COLORREF rgb(unsigned r,unsigned g,unsigned b){return r|(g<<8)|(b<<16);}
static void updateTheme(HWND w){
    HIGHCONTRASTA hc={0};hc.cbSize=sizeof(hc);
    contrastMode=SystemParametersInfoA(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) &&
                 (hc.dwFlags&HCF_HIGHCONTRASTON);
    DWORD light=1,n=sizeof(light),type=0;
    SHGetValueA(HKEY_CURRENT_USER,"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                "AppsUseLightTheme",&type,&light,&n);
    int dark=!contrastMode && !light && type==REG_DWORD;
    if(DwmSetWindowAttribute(w,20,&dark,sizeof(dark))<0)
        DwmSetWindowAttribute(w,19,&dark,sizeof(dark));
    canvas=contrastMode?GetSysColor(COLOR_WINDOW):(dark?rgb(29,31,34):rgb(244,246,248));
    surface=contrastMode?canvas:(dark?rgb(39,42,46):rgb(255,255,255));
    ink=contrastMode?GetSysColor(COLOR_WINDOWTEXT):(dark?rgb(244,245,247):rgb(28,31,35));
    secondary=contrastMode?ink:(dark?rgb(194,199,205):rgb(77,85,92));
    field=contrastMode?canvas:(dark?rgb(51,55,60):rgb(248,249,251));
    accent=GetSysColor(COLOR_HIGHLIGHT);onAccent=GetSysColor(COLOR_HIGHLIGHTTEXT);
    DWORD argb=0;BOOL opaque=FALSE;
    if(!contrastMode && DwmGetColorizationColor(&argb,&opaque)==0){
        unsigned r=(argb>>16)&255,g=(argb>>8)&255,b=argb&255;
        accent=rgb(r,g,b);
        /* sRGB relative luminance lookup, scaled to 0..10000. */
        unsigned lum=2126u*linearChannel[r]+7152u*linearChannel[g]+722u*linearChannel[b];
        onAccent=lum>=17910000u?0:0xffffff;
    }
    themeReady=1;
}
static void fill(HDC dc,int x,int y,int rightEdge,int bottom,COLORREF color){
    RECT r={x,y,rightEdge,bottom};FillRect(dc,&r,brush(dc,color));
}
static void paintBackground(HWND w,HDC dc){
    RECT r;GetClientRect(w,&r);FillRect(dc,&r,brush(dc,canvas));
    fill(dc,20,62,448,392,surface);
    fill(dc,20,62,24,392,accent);
}
static void paintAction(DRAWITEMSTRUCT *d){
    int primary=d->CtlID==APPLY;
    int pressed=(d->itemState&ODS_SELECTED)!=0;
    COLORREF bg=primary?accent:field;
    COLORREF fg=primary?onAccent:ink;
    if(pressed){COLORREF tmp=bg;bg=fg;fg=tmp;}
    RECT r=d->rcItem;
    FillRect(d->hDC,&r,brush(d->hDC,bg));
    if(!primary || contrastMode)FrameRect(d->hDC,&r,brush(d->hDC,fg));
    SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,fg);
    HGDIOBJ old=SelectObject(d->hDC,bodyFont?bodyFont:GetStockObject(DEFAULT_GUI_FONT));
    char label[64];GetWindowTextA(d->hwndItem,label,sizeof(label));
    DrawTextA(d->hDC,label,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    SelectObject(d->hDC,old);
    if((d->itemState&ODS_FOCUS) && !(d->itemState&ODS_NOFOCUSRECT)){
        InflateRect(&r,-4,-4);DrawFocusRect(d->hDC,&r);
    }
}
static LRESULT controlColor(UINT msg,HDC dc,HWND child){
    int id=GetDlgCtrlID(child);
    COLORREF bg=msg==WM_CTLCOLOREDIT?field:
        (id==TITLE || id==HINT || id==STARTUP || id==STATUS || id==DIAG)?canvas:surface;
    SetBkColor(dc,bg);SetTextColor(dc,(id==HINT||id==STATUS)?secondary:ink);
    return (LRESULT)brush(dc,bg);
}
