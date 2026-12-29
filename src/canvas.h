#pragma once
#include <dwrite.h>
#include <wincodec.h>
#include <windowsx.h>
#include <array>
#include <cmath>
#include <map>
#include <chrono>
#include <memory>
#include <string_view>
#include <unordered_set>
#include "screens.h"

using Color = unsigned;
using Matrix = D2D1::Matrix3x2F;
using Point = D2D1_POINT_2F;
constexpr Color white=0xffffff, ink=0x15161a, blue=0x087cff;
static const wchar_t* fluent=L"Segoe Fluent Icons";
// Windows 10 has an older set of the same signs, and in its early builds another number for the dark title.
void darkTitle(HWND w,BOOL dark){if(FAILED(DwmSetWindowAttribute(w,20,&dark,sizeof(dark))))DwmSetWindowAttribute(w,19,&dark,sizeof(dark));}
static ID2D1Factory* gfx;
static IDWriteFactory* fonts;
static IWICImagingFactory* wic;
template<class T> void drop(T*& obj){if(obj)obj->Release();obj=nullptr;}
void check(HRESULT hr){ if(FAILED(hr)) ExitProcess(hr); }

void startGraphics(){
    check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&gfx));
    check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)&fonts));
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
    IDWriteFontCollection* all=nullptr;UINT32 at=0;BOOL found=FALSE;
    if(SUCCEEDED(fonts->GetSystemFontCollection(&all))&&SUCCEEDED(all->FindFamilyName(fluent,&at,&found)))
        if(!found||wcsstr(GetCommandLineW(),L"/mdl2"))fluent=L"Segoe MDL2 Assets"; // the switch is for the previews
    drop(all);
}
// The texts of the interface are laid out for Russian. A longer translation gets a smaller letter instead of dots.
static bool translated(const wstring& s){
    static const auto all=[]{unordered_set<wstring_view> v;for(auto& w:words)v.insert(w[language()]);return v;}();
    return all.count(s)>0;
}
void stopGraphics(){drop(wic);drop(fonts);drop(gfx);}

struct Box {
    float x,y,w,h;
    D2D1_RECT_F rect() const { return {x,y,x+w,y+h}; }
    bool has(float a,float b) const { return a>=x&&b>=y&&a<x+w&&b<y+h; }
};
// The light of a time of day laid over a picture, like the dynamic desktops of macOS.
// shortcut: fixed hours, take sunrise and sunset from the forecast if the seasons should count.
struct Tone {
    float hour,red,green,blue,gamma,colour;
    static Tone at(int minute){
        static constexpr Tone day[]={{0,.42f,.50f,.78f,1,.70f},{5,.42f,.50f,.78f,1,.70f},{7.5f,1.10f,1,.96f,.80f,.95f},
            {12,.95f,1.04f,1.16f,.62f,.72f},{16,1,1.03f,1.06f,.72f,.85f},{19,1,1,1,1,1},{22.5f,.42f,.50f,.78f,1,.70f},{24,.42f,.50f,.78f,1,.70f}};
        float h=clamp(minute/60.f,0.f,23.99f);
        int i=0;while(h>=day[i+1].hour)i++;
        auto& a=day[i];auto& b=day[i+1];float f=(h-a.hour)/(b.hour-a.hour);
        auto mix=[f](float x,float y){return x+(y-x)*f;};
        return {h,mix(a.red,b.red),mix(a.green,b.green),mix(a.blue,b.blue),mix(a.gamma,b.gamma),mix(a.colour,b.colour)};
    }
    void apply(BYTE* px,size_t count)const{ // opaque BGRA
        BYTE map[3][256];const float gain[]={blue,green,red};
        for(int j=0;j<3;j++)for(int v=0;v<256;v++)map[j][v]=BYTE(min(255.f,255*gain[j]*powf(v/255.f,gamma)+.5f));
        const int k=lround(colour*256);
        for(;count--;px+=4){
            int gray=(px[0]*29+px[1]*150+px[2]*77)>>8;
            for(int j=0;j<3;j++)px[j]=map[j][clamp(gray+((px[j]-gray)*k>>8),0,255)];
        }
    }
};
struct Shot;
struct Canvas {
    int width,height;
    shared_ptr<Shot> behind;     // what the glass shows, see glass.h
    int originX=0,originY=0;     // the place of this canvas on the screen
    struct Light {float x=0,y=0,power=0,unit=1;} light; // where the pointer lights the rim of the glass, in pixels
    Box plate{};                 // the first glass plate of this drawing, in pixels
    map<array<int,8>,ID2D1Bitmap*> panes;
    void dropPanes(){for(auto& p:panes)drop(p.second);panes.clear();}
    HDC dc;
    HBITMAP bmp;
    HGDIOBJ old;
    void* pixels=nullptr;
    ID2D1DCRenderTarget* rt=nullptr;
    ID2D1SolidColorBrush* brush=nullptr;
    ID2D1StrokeStyle* round=nullptr;
    ID2D1Bitmap* lake=nullptr;
    map<int,ID2D1Bitmap*> thumbs;
    ID2D1Bitmap* atlas=nullptr;
    int atlasDay=-1,atlasSize=0;
    map<tuple<float,int,const wchar_t*>,IDWriteTextFormat*> formats;
    Canvas(int w,int h):width(w),height(h){
        dc=CreateCompatibleDC(nullptr);
        BITMAPINFO bm{};bm.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        bmp=CreateDIBSection(dc,&bm,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!pixels)ExitProcess(10);
        old=SelectObject(dc,bmp);
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        check(gfx->CreateDCRenderTarget(&props,&rt));
        RECT r{0,0,w,h}; check(rt->BindDC(dc,&r));
        check(rt->CreateSolidColorBrush(D2D1::ColorF(0),&brush));
        auto style=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,
                   D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
        check(gfx->CreateStrokeStyle(style,nullptr,0,&round));
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    Canvas(const Canvas&)=delete;
    ~Canvas(){
        for(auto& entry:formats)drop(entry.second);
        for(auto& entry:thumbs)drop(entry.second);
        drop(atlas);dropPanes();
        drop(brush);drop(lake);drop(round);drop(rt);
        SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
    }
    void begin(){
        plate={};rt->BeginDraw();rt->SetTransform(Matrix::Identity());rt->Clear(D2D1::ColorF(0,0.f));
    }
    bool end(){return SUCCEEDED(rt->EndDraw());}
    void show(HWND window,int x,int y,BYTE opacity=255){
        POINT dst{x+screen::here.x,y+screen::here.y},src{};SIZE size{width,height};BLENDFUNCTION blend{AC_SRC_OVER,0,opacity,AC_SRC_ALPHA};
        UpdateLayeredWindow(window,nullptr,&dst,&size,dc,&src,0,&blend,ULW_ALPHA);
    }
    bool save(const wchar_t* path){
        IWICStream* stream=nullptr;IWICBitmapEncoder* enc=nullptr;IWICBitmapFrameEncode* frame=nullptr;auto fmt=GUID_WICPixelFormat32bppBGRA;
        bool ok=SUCCEEDED(wic->CreateStream(&stream))&&SUCCEEDED(stream->InitializeFromFilename(path,GENERIC_WRITE))&&
            SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&enc))&&SUCCEEDED(enc->Initialize(stream,WICBitmapEncoderNoCache))&&
            SUCCEEDED(enc->CreateNewFrame(&frame,nullptr))&&SUCCEEDED(frame->Initialize(nullptr))&&SUCCEEDED(frame->SetSize(width,height))&&
            SUCCEEDED(frame->SetPixelFormat(&fmt))&&SUCCEEDED(frame->WritePixels(height,width*4,height*width*4,(BYTE*)pixels))&&
            SUCCEEDED(frame->Commit())&&SUCCEEDED(enc->Commit());
        drop(frame);drop(enc);drop(stream);return ok;
    }
    ID2D1SolidColorBrush* color(Color c,float a=1){
        brush->SetColor(D2D1::ColorF(c,a)); return brush;
    }
    void box(Box b,float r,Color c,float a=1,float pen=0){
        auto rr=D2D1::RoundedRect(b.rect(),r,r);
        if(pen)rt->DrawRoundedRectangle(rr,color(c,a),pen);
        else rt->FillRoundedRectangle(rr,color(c,a));
    }
    void grad(Box b,float r,Color top,Color bot,float a=1,float z=1,bool diagonal=false){
        D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(top,a)},{1,D2D1::ColorF(bot,z)}};
        ID2D1GradientStopCollection* list=nullptr;ID2D1LinearGradientBrush* g=nullptr;
        check(rt->CreateGradientStopCollection(stops,2,&list));
        check(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(
            {b.x,b.y},{b.x+(diagonal?b.w:0),b.y+b.h}),list,&g));
        rt->FillRoundedRectangle(D2D1::RoundedRect(b.rect(),r,r),g);drop(g);drop(list);
    }
    void ellipse(float x,float y,float rx,float ry,Color c,float a=1,float pen=0){
        auto e=D2D1::Ellipse({x,y},rx,ry);
        if(pen)rt->DrawEllipse(e,color(c,a),pen);else rt->FillEllipse(e,color(c,a));
    }
    void dot(float x,float y,float r,Color c,float a=1,float pen=0){ellipse(x,y,r,r,c,a,pen);}
    // A notch: flat against the screen edge, with corners flowing outwards into it.
    // A positive top rounds the upper corners inwards instead, like a pill.
    void notch(Box b,float r,float top,Color c,float a=1){
        float e=abs(top);
        path({b.x+top,b.y},[&](auto s){
            auto curve=[&](Point control,Point end){s->AddQuadraticBezier({control,end});};
            curve({b.x,b.y},{b.x,b.y+e});
            s->AddLine({b.x,b.y+b.h-r});curve({b.x,b.y+b.h},{b.x+r,b.y+b.h});
            s->AddLine({b.x+b.w-r,b.y+b.h});curve({b.x+b.w,b.y+b.h},{b.x+b.w,b.y+b.h-r});
            s->AddLine({b.x+b.w,b.y+e});curve({b.x+b.w,b.y},{b.x+b.w-top,b.y});
        },c,a);
    }
    template<class F> void clipped(Box b,float radius,F draw){
        ID2D1RoundedRectangleGeometry* geometry=nullptr;
        check(gfx->CreateRoundedRectangleGeometry(D2D1::RoundedRect(b.rect(),radius,radius),&geometry));
        rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(),geometry),nullptr);
        draw();rt->PopLayer();drop(geometry);
    }
    void glow(float x,float y,float rx,float ry,Color tone,float opacity){
        D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(tone,opacity)},{1,D2D1::ColorF(tone,0.f)}};
        ID2D1GradientStopCollection* list=nullptr;ID2D1RadialGradientBrush* g=nullptr;
        check(rt->CreateGradientStopCollection(stops,2,&list));
        check(rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({x,y},{0,0},rx,ry),list,&g));
        rt->FillEllipse(D2D1::Ellipse({x,y},rx,ry),g);drop(g);drop(list);
    }
    // A part of a circle, clockwise from the top.
    void ring(float x,float y,float r,float part,float pen,Color c,float a=1){
        if(part>=.999f)dot(x,y,r,c,a,pen);
        else if(part>0)path({x,y-r},[&](auto s){
            for(int j=1;j<=48;j++){float turn=6.283185f*part*j/48;s->AddLine({x+r*sinf(turn),y-r*cosf(turn)});}
        },c,a,pen);
    }
    void line(float x,float y,float x2,float y2,float pen,Color c,float a=1){
        rt->DrawLine({x,y},{x2,y2},color(c,a),pen,round);
    }
    template<class F> void path(Point p,F commands,Color c,float a=1,float pen=0){
        ID2D1PathGeometry* geometry=nullptr;ID2D1GeometrySink* sink=nullptr;
        check(gfx->CreatePathGeometry(&geometry)); check(geometry->Open(&sink));
        sink->BeginFigure(p,pen?D2D1_FIGURE_BEGIN_HOLLOW:D2D1_FIGURE_BEGIN_FILLED);
        commands(sink);sink->EndFigure(pen?D2D1_FIGURE_END_OPEN:D2D1_FIGURE_END_CLOSED);
        check(sink->Close());drop(sink);
        if(pen)rt->DrawGeometry(geometry,color(c,a),pen,round);else rt->FillGeometry(geometry,color(c,a));
        drop(geometry);
    }
    void poly(initializer_list<Point> p, Color c,float a=1,float pen=0){
        path(*p.begin(),[&](auto s){s->AddLines(p.begin()+1,p.size()-1);},c,a,pen);
    }
    void text(const wstring& str,Box b,float size,Color c,int weight=400,int align=0,
              float alpha=1,const wchar_t* family=L"Segoe UI"){
        if(b.w<=0||b.h<=0||str.empty())return;
        if(language()!=Ru&&family!=fluent&&translated(str)){
            static map<tuple<wstring,float,int>,float> known;
            auto [it,fresh]=known.try_emplace({str,size,weight});if(fresh)it->second=textWidth(str,size,weight,family);
            const float room=align==1&&b.w>60?b.w-12:b.w;
            if(it->second>room)size=max(size*.72f,floorf(size*room/it->second*4)/4);
        }
        auto& f=formats[{size,weight,family}];
        if(!f){
            check(fonts->CreateTextFormat(family,nullptr,DWRITE_FONT_WEIGHT(weight),
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,localeName(),&f));
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            IDWriteInlineObject* dots=nullptr;DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            if(SUCCEEDED(fonts->CreateEllipsisTrimmingSign(f,&dots))){f->SetTrimming(&trim,dots);drop(dots);}
        }
        f->SetTextAlignment(align==0?DWRITE_TEXT_ALIGNMENT_LEADING:
                            align==1?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);
        rt->DrawText(str.c_str(),str.size(),f,b.rect(),color(c,alpha),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    // A line that is being typed: the caret stands right after the last letter, the end of a long line stays in sight.
    void typed(const wstring& str,Box b,float size,Color c,Color tone,int weight=400,bool caret=true){
        const float w=textWidth(str,size,weight),x=b.x-max(0.f,w+4-b.w),at=x+w+1,mid=b.y+b.h/2;
        rt->PushAxisAlignedClip(b.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
        text(str,{x,b.y,w+size,b.h},size,c,weight);
        if(caret)line(at,mid-size*.62f,at,mid+size*.62f,max(1.4f,size*.08f),tone);
        rt->PopAxisAlignedClip();
    }
    static float textWidth(const wstring& str,float size,int weight=400,const wchar_t* family=L"Segoe UI"){
        IDWriteTextFormat* f=nullptr;IDWriteTextLayout* l=nullptr;DWRITE_TEXT_METRICS m{};
        if(!str.empty()&&SUCCEEDED(fonts->CreateTextFormat(family,nullptr,DWRITE_FONT_WEIGHT(weight),
            DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,localeName(),&f))&&
           SUCCEEDED(fonts->CreateTextLayout(str.c_str(),str.size(),f,4000,100,&l)))l->GetMetrics(&m);
        drop(l);drop(f);return m.widthIncludingTrailingWhitespace;
    }
    void sym(wchar_t ch,Box b,float size,Color c,float a=1){
        if(ch==0xe917&&fluent[6]==L'M')ch=0xe823; // the only sign that Windows 10 does not have
        text(wstring(1,ch),b,size,c,400,1,a,fluent);
    }
    // The user's own pictures lie in one folder: the background and the one of the picture widget.
    static constexpr int own=100,ownArt=101;
    static inline wstring ownName,artName;
    static inline unsigned ownEdition=0; // grows when another picture is chosen
    unsigned edition=0;
    static wstring wallFolder(){return root+L"\\Wallpapers";}
    // A video has a still picture beside it.
    static wstring ownPath(int id=own){
        auto& name=id==own?ownName:artName;if(name.empty())return L"";
        auto path=wallFolder()+L"\\"+name;return exists(path+L".png")?path+L".png":path;
    }
    static bool readable(const wstring& file){
        IWICBitmapDecoder* decoder=nullptr;IWICBitmapFrameDecode* frame=nullptr;UINT w=0,h=0;
        bool ok=SUCCEEDED(wic->CreateDecoderFromFilename(file.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder))&&
            SUCCEEDED(decoder->GetFrame(0,&frame))&&SUCCEEDED(frame->GetSize(&w,&h))&&w&&h;
        drop(frame);drop(decoder);return ok;
    }
    // Minute of the day for a picture that follows the time, or -1 to leave it as it is.
    ID2D1Bitmap* lit(IWICBitmapSource* from,int minute){
        ID2D1Bitmap* img=nullptr;UINT w=0,h=0;
        if(minute<0||FAILED(from->GetSize(&w,&h))){rt->CreateBitmapFromWicBitmap(from,&img);return img;}
        vector<BYTE> px(size_t(w)*h*4);
        if(FAILED(from->CopyPixels(nullptr,w*4,UINT(px.size()),px.data())))return nullptr;
        Tone::at(minute).apply(px.data(),size_t(w)*h);
        rt->CreateBitmap(D2D1::SizeU(w,h),px.data(),w*4,D2D1::BitmapProperties(
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&img);
        return img;
    }
    int litMinute=-1; // the light of the small copies kept below
    ID2D1Bitmap* ownBitmap(int id,UINT most,int minute){
        IWICBitmapDecoder* decoder=nullptr;IWICBitmapFrameDecode* frame=nullptr;
        IWICBitmapScaler* scaler=nullptr;IWICFormatConverter* conv=nullptr;ID2D1Bitmap* img=nullptr;UINT w=0,h=0;
        if(SUCCEEDED(wic->CreateDecoderFromFilename(ownPath(id).c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder))&&
           SUCCEEDED(decoder->GetFrame(0,&frame))&&SUCCEEDED(frame->GetSize(&w,&h))&&w&&h&&
           SUCCEEDED(wic->CreateBitmapScaler(&scaler))&&SUCCEEDED(wic->CreateFormatConverter(&conv))){
            double k=min(1.,double(most)/max(w,h));
            if(SUCCEEDED(scaler->Initialize(frame,max(1u,UINT(w*k)),max(1u,UINT(h*k)),WICBitmapInterpolationModeFant))&&
               SUCCEEDED(conv->Initialize(scaler,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))
                img=lit(conv,minute);
        }
        drop(conv);drop(scaler);drop(frame);drop(decoder);return img;
    }
    void photo(Box b,int id=2,int minute=-1){
        bool thumbnail=b.w<=460&&b.h<=300,keep=id==2&&minute<0;
        int key=minute<0?id:id+1000; // small copies in the light of the day are kept apart
        if(thumbnail&&minute>=0&&minute!=litMinute){
            for(auto& entry:thumbs)if(entry.first>=1000)drop(entry.second);
            litMinute=minute;
        }
        if(edition!=ownEdition){for(int k:{own,ownArt,own+1000,ownArt+1000})drop(thumbs[k]);edition=ownEdition;}
        ID2D1Bitmap* img=thumbnail?thumbs[key]:keep?lake:nullptr;
        if(!img&&(id==own||id==ownArt)){
            img=ownBitmap(id,thumbnail?640:3840,minute);
            if(!img){photo(b,2,minute);return;}
            if(thumbnail)thumbs[key]=img;
        }
        if(!img){
            HRSRC res=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
            if(!res)return;
            BYTE* bytes=(BYTE*)LockResource(LoadResource(nullptr,res));
            IWICStream* stream=nullptr;IWICBitmapDecoder* decoder=nullptr;
            IWICBitmapFrameDecode* frame=nullptr;IWICFormatConverter* conv=nullptr;
            check(wic->CreateStream(&stream));
            check(stream->InitializeFromMemory(bytes,SizeofResource(nullptr,res)));
            check(wic->CreateDecoderFromStream(stream,nullptr,WICDecodeMetadataCacheOnLoad,&decoder));
            check(decoder->GetFrame(0,&frame));check(wic->CreateFormatConverter(&conv));
            check(conv->Initialize(frame,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
            if(thumbnail){
                IWICBitmapScaler* scaler=nullptr;check(wic->CreateBitmapScaler(&scaler));
                check(scaler->Initialize(conv,640,360,WICBitmapInterpolationModeFant));
                img=lit(scaler,minute);if(!img)ExitProcess(11);
                drop(scaler);thumbs[key]=img;
            }else{
                img=lit(conv,minute);if(!img)ExitProcess(11);
                if(keep)lake=img;
            }
            drop(conv);drop(frame);drop(decoder);drop(stream);
        }
        auto size=img->GetSize();float k=min(size.width/b.w,size.height/b.h);
        float x=(size.width-b.w*k)/2,y=(size.height-b.h*k)/2;
        rt->DrawBitmap(img,b.rect(),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                       D2D1::RectF(x,y,size.width-x,size.height-y));
        if(!thumbnail&&!keep)drop(img);
    }
    void shadow(Box b,float r,float opacity=.25f,float spread=.8f){
        for(int j=1;j<=10;j++){
            float f=j*spread;
            box({b.x-f,b.y+3-f,b.w+2*f,b.h+2*f},r+f,0,opacity*(11-j)/55);
        }
    }
};
struct Transform {
    Canvas& c;
    Matrix previous;
    Transform(Canvas& cv,Matrix m):c(cv){c.rt->GetTransform(&previous);c.rt->SetTransform(m*previous);}
    ~Transform(){c.rt->SetTransform(previous);}
};
static Matrix at(float x,float y,float scale=1){
    return Matrix::Scale(scale,scale)*Matrix::Translation(x,y);
}
static SYSTEMTIME today;
static wstring two(int n){return (n<10?L"0":L"")+to_wstring(n);}
static wstring clockText(){return two(today.wHour)+L":"+two(today.wMinute);}
static const wchar_t* months[]={L"",ru(L"января"),ru(L"февраля"),ru(L"марта"),ru(L"апреля"),ru(L"мая"),ru(L"июня"),
    ru(L"июля"),ru(L"августа"),ru(L"сентября"),ru(L"октября"),ru(L"ноября"),ru(L"декабря")};
static const wchar_t* days[]={ru(L"Вс"),ru(L"Пн"),ru(L"Вт"),ru(L"Ср"),ru(L"Чт"),ru(L"Пт"),ru(L"Сб")};
static wstring dayMonth(int day,int month,int year=0){
    wstring d=to_wstring(day),m=months[month],y=to_wstring(year);
    switch(language()){
    case Zh:return (year?y+L"年":L"")+m+d+L"日";
    case En:return m+L" "+d+(year?L", "+y:L"");
    case De:case Sk:d+=L".";break;
    }
    return d+L" "+m+(year?L" "+y:L"");
}
static wstring dateText(){
    auto day=dayMonth(today.wDay,today.wMonth);
    return language()==Zh?day+L" "+days[today.wDayOfWeek]:wstring(days[today.wDayOfWeek])+L", "+day;
}
static wstring dayLetter(int i){return wstring(1,days[i][language()==Zh]);}
