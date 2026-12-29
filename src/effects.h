#pragma once
#include "motion.h"

namespace motion {
// Takes the colour and a part of the strength out of a picture. q: 0 as it is, 1 quite pale.
inline void pale(DWORD* to,const DWORD* from,size_t n,float q){
    const unsigned gray=unsigned(218*q),left=unsigned(256*(1-.36f*q));
    for(size_t i=0;i<n;i++){
        const unsigned p=from[i],b=p&255,g=p>>8&255,r=p>>16&255,y=(29*b+150*g+77*r)>>8;
        auto part=[&](unsigned v){return ((v*(256-gray)+y*gray)>>8)*left>>8;};
        to[i]=part(b)|part(g)<<8|part(r)<<16|((p>>24)*left>>8)<<24;
    }
}
// A layer keeps its last drawing while it travels. Only redraw its vector content
// when the content actually changes, not on every move or opacity update.
struct Layer {
    HWND window=nullptr;
    int x=0,y=0;
    float dx=0,dy=0;
    bool wanted=false,dirty=false;
    Tween reveal,raise,fade,travelX,travelY,quiet; // quiet: stands pale behind the windows
    void moveTo(int left,int top,double t,int delay){
        int ox=x+lround(travelX.value(t)),oy=y+lround(travelY.value(t));
        x=left;y=top;
        bool animate=wanted&&options.desktop;
        travelX.play(t,ox-x,0,animate?430:0,animate?delay:0);
        travelY.play(t,oy-y,0,animate?430:0,animate?delay:0);
        dirty=true;frames.request();
    }
    void stopMove(double t){
        x+=lround(travelX.value(t));y+=lround(travelY.value(t));
        travelX.snap(0);travelY.snap(0);
    }
    unique_ptr<Canvas> image,old,blended,faint;

    void set(HWND w,int left,int top,int width,int height,bool transition=false){
        window=w;
        if(x!=left||y!=top){travelX.snap(0);travelY.snap(0);}
        x=left;y=top;
        if(transition&&options.desktop&&image&&image->width==width&&image->height==height&&wanted){
            old=move(image);fade.play(now(),0,1,370);frames.request();
        }else{old.reset();blended.reset();}
        if(!image||image->width!=width||image->height!=height)image=make_unique<Canvas>(width,height);
        dirty=true;
    }
    void cancel(){
        wanted=dirty=false;travelX.snap(0);travelY.snap(0);reveal.snap(0);raise.snap(0);old.reset();blended.reset();
        if(window&&IsWindowVisible(window))ShowWindow(window,SW_HIDE);
    }
    void aim(bool on,float ms,float delay=0){
        if(!image||!window)return;
        if(wanted!=on){
            wanted=on;
            reveal.aim(now(),on,ms,delay);
            if(!on)raise.snap(0);
            dirty=true;
        }else if(!ms&&reveal.span){reveal.snap(on);dirty=true;}
        if(wanted&&!IsWindowVisible(window))dirty=true;
    }
    void lift(bool hovered){
        raise.aim(now(),hovered?1:0,options.desktop?170:0);
        dirty=true;frames.request();
    }
    void calm(bool on,float ms){
        if(quiet.to==float(on))return;
        quiet.aim(now(),on,ms);dirty=true;frames.request();
    }
    bool present(double t){
        if(!dirty||!window||!image)return false;
        bool more=reveal.active(t)||raise.active(t)||travelX.active(t)||travelY.active(t);
        float f=reveal.value(t);
        if(!wanted&&!more){
            cancel();
            return false;
        }
        Canvas* src=image.get();
        if(old){
            if(fade.active(t)){
                if(!blended)blended=make_unique<Canvas>(image->width,image->height);
                BitBlt(blended->dc,0,0,image->width,image->height,old->dc,0,0,SRCCOPY);
                BLENDFUNCTION b{AC_SRC_OVER,0,BYTE(fade.value(t)*255),0};
                AlphaBlend(blended->dc,0,0,image->width,image->height,image->dc,
                           0,0,image->width,image->height,b);
                // GDI's constant-alpha path does not preserve alpha. Both pictures
                // share the exact same rounded mask. Restore it at the edges.
                GdiFlush();
                auto pixels=(DWORD*)blended->pixels,mask=(DWORD*)image->pixels;
                for(int i=0;i<image->width*image->height;++i)
                    pixels[i]=(pixels[i]&0xffffff)|(mask[i]&0xff000000);
                src=blended.get();more=true;
            }else{old.reset();blended.reset();}
        }
        if(quiet.active(t))more=true;
        if(float q=quiet.value(t);q>.004f){
            if(!faint||faint->width!=src->width||faint->height!=src->height)faint=make_unique<Canvas>(src->width,src->height);
            GdiFlush();pale((DWORD*)faint->pixels,(const DWORD*)src->pixels,size_t(src->width)*src->height,q);src=faint.get();
        }
        float moveBy=1-f;
        src->show(window,x+lround(dx*moveBy+travelX.value(t)),y+lround(dy*moveBy-raise.value(t)*4+travelY.value(t)),
                  BYTE(clamp(lround(255*f),1L,255L)));
        if(!IsWindowVisible(window))ShowWindow(window,SW_SHOWNOACTIVATE);
        dirty=more;
        if(more)frames.request();else faint.reset(); // the window keeps its own copy
        return more;
    }
};

// The previous page lives only for the duration of the slide. Content and
// hit testing remain those of the new page throughout the transition.
struct Slide {
    unique_ptr<Canvas> before,buffer;
    Tween progress;
    int direction=0;
    void start(unique_ptr<Canvas>& surface,int dir){
        if(!options.panels||!surface)return;
        before=move(surface);direction=dir;
        progress.play(now(),0,1,dir?235:285);frames.request();
    }
    void finish(){before.reset();buffer.reset();}
    Canvas& compose(Canvas& next,double time){
        int w=next.width,h=next.height;
        if(!before||!progress.active(time)||before->width!=w||before->height!=h){
            finish();return next;
        }
        if(!buffer||buffer->width!=w||buffer->height!=h)buffer=make_unique<Canvas>(w,h);
        float t=progress.progress(time);
        int dx=lround(direction*(1-ease(t))*min(54.f,w*.055f));
        BitBlt(buffer->dc,0,0,w,h,before->dc,0,0,SRCCOPY);
        BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(255*smooth(t)),0};
        AlphaBlend(buffer->dc,dx,0,w,h,next.dc,0,0,w,h,blend);
        frames.request();
        return *buffer;
    }
};

// Map scanlines of MacDesktop's own client bitmap onto a tapering surface.
// The edge nearest the dock begins to contract before the opposite edge.
struct Fold {
    unique_ptr<Canvas> surface;
    ID2D1Bitmap* bitmap=nullptr;
    Tween amount;
    bool returning=false;
    Box source{},dest{};
    int side=0,x=0,y=0;
    HWND overlay=nullptr;
    void clear(){
        if(overlay)ShowWindow(overlay,SW_HIDE);
        drop(bitmap);surface.reset();returning=false;
    }
    bool prepare(const Canvas& page,Box from,Box to,int edge){
        side=edge;
        x=floor(min(from.x,to.x));y=floor(min(from.y,to.y));
        int w=int(ceil(max(from.x+from.w,to.x+to.w)))-x;
        int h=int(ceil(max(from.y+from.h,to.y+to.h)))-y;
        if(w<1||h<1||int64_t(w)*h>9500000)return false;
        from.x-=x;from.y-=y;to.x-=x;to.y-=y;
        source=from;dest=to;
        surface=make_unique<Canvas>(w,h);
        auto fmt=D2D1::BitmapProperties(D2D1::PixelFormat(
            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        GdiFlush();
        if(FAILED(surface->rt->CreateBitmap(D2D1::SizeU(page.width,page.height),
            page.pixels,page.width*4,fmt,&bitmap))){clear();return false;}
        return true;
    }
    void draw(float p){
        Canvas& c=*surface;
        c.begin();
        c.rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        auto sz=bitmap->GetSize();
        float travel=smooth((p-.13f)/.87f);
        int count=int(side?sz.width:sz.height);
        // Round only the shared boundaries so neighbouring strips never leave cracks.
        auto section=[&](float u){
            float distance=side==2?u:1-u;
            float squeeze=smooth((p-.38f*distance)/.62f);
            float k=.76f*squeeze+.24f*travel;
            if(side)return Box{round(mix(source.x+source.w*u,dest.x+dest.w*u,travel)),
                mix(source.y,dest.y,k),0,mix(source.h,dest.h,k)};
            return Box{mix(source.x,dest.x,k),
                round(mix(source.y+source.h*u,dest.y+dest.h*u,travel)),mix(source.w,dest.w,k),0};
        };
        Box a=section(0);
        int start=0;
        for(int i=1;i<=count;i++){
            Box b=section(float(i)/count);
            if(side?a.x==b.x:a.y==b.y)continue;
            D2D1_RECT_F src;
            if(side){a.w=b.x-a.x;src={float(start),0,float(i),sz.height};}
            else {a.h=b.y-a.y;src={0,float(start),sz.width,float(i)};}
            c.rt->DrawBitmap(bitmap,a.rect(),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,src);
            a=b;start=i;
        }
        c.end();
    }
    bool frame(double t){
        if(!bitmap)return false;
        if(!amount.active(t)){clear();return false;}
        float p=returning?1-amount.progress(t):amount.progress(t);
        draw(p);
        float alpha=(1-smooth((p-.71f)/.29f))*(returning?smooth(p/.14f):1.f);
        surface->show(overlay,x,y,BYTE(255*alpha));
        if(!IsWindowVisible(overlay))ShowWindow(overlay,SW_SHOWNOACTIVATE);
        frames.request();return true;
    }
};
}
