#pragma once
#include "canvas.h"
#include <cstdint>
#include <thread>
// Glass that bends what lies behind it. The picture behind is taken once, when a window opens,
// so nothing is computed while the window only stands there.
struct Shot {
    int x=0,y=0,w=0,h=0; // on the screen
    unsigned id=0;
    vector<uint32_t> px;
    struct Soft {int w=0,h=0,step=1;vector<uint32_t> px;};
    map<int,Soft> soft; // blurred copies, made when first needed
    static unsigned fresh(){static unsigned n=0;return ++n;}
    static shared_ptr<Shot> from(const void* pixels,int width,int height,RECT r,int left=0,int top=0){
        RECT all{0,0,width,height},part{};auto s=make_shared<Shot>();
        if(!pixels||!IntersectRect(&part,&r,&all))return nullptr;
        s->x=part.left+left;s->y=part.top+top;s->w=part.right-part.left;s->h=part.bottom-part.top;s->id=fresh();s->px.resize(size_t(s->w)*s->h);
        for(int j=0;j<s->h;j++)memcpy(&s->px[size_t(j)*s->w],static_cast<const uint32_t*>(pixels)+size_t(part.top+j)*width+part.left,size_t(s->w)*4);
        return s;
    }
    // What the screen shows in this place now. The caller's own window must be hidden.
    static shared_ptr<Shot> screen(RECT r){
        InflateRect(&r,40,40);RECT all{0,0,screen::width(),screen::height()},part{};
        if(!IntersectRect(&part,&r,&all))return nullptr;
        int w=part.right-part.left,h=part.bottom-part.top;void* bits=nullptr;shared_ptr<Shot> out;
        HDC from=GetDC(nullptr),dc=CreateCompatibleDC(from);
        BITMAPINFO bm{};bm.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        if(HBITMAP bmp=CreateDIBSection(dc,&bm,DIB_RGB_COLORS,&bits,nullptr,0)){
            auto old=SelectObject(dc,bmp);
            if(BitBlt(dc,0,0,w,h,from,part.left+screen::here.x,part.top+screen::here.y,SRCCOPY)){GdiFlush();out=Shot::from(bits,w,h,{0,0,w,h},part.left,part.top);}
            SelectObject(dc,old);DeleteObject(bmp);
        }
        DeleteDC(dc);ReleaseDC(nullptr,from);return out;
    }
    const Soft& blurred(int radius){
        auto& s=soft[radius];if(!s.px.empty())return s;
        s.step=radius>10?4:radius>4?2:1;s.w=max(1,(w+s.step-1)/s.step);s.h=max(1,(h+s.step-1)/s.step);s.px.resize(size_t(s.w)*s.h);
        for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++){
            unsigned sum[3]{},n=0;
            for(int b=j*s.step;b<min(h,(j+1)*s.step);b++)for(int a=i*s.step;a<min(w,(i+1)*s.step);a++){auto p=px[size_t(b)*w+a];sum[0]+=p&255;sum[1]+=p>>8&255;sum[2]+=p>>16&255;n++;}
            s.px[size_t(j)*s.w+i]=sum[0]/n|sum[1]/n<<8|sum[2]/n<<16;
        }
        // Three passes of a running mean look like a real blur.
        const int r=max(1,radius/s.step*6/10);vector<uint32_t> line(max(s.w,s.h));
        auto pass=[&](uint32_t* p,int n,int stride){
            for(int i=0;i<n;i++)line[i]=p[size_t(i)*stride];
            int sum[3]{};auto add=[&](int i,int k){auto v=line[clamp(i,0,n-1)];sum[0]+=k*int(v&255);sum[1]+=k*int(v>>8&255);sum[2]+=k*int(v>>16&255);};
            for(int i=-r;i<=r;i++)add(i,1);
            const int all=2*r+1;
            for(int i=0;i<n;i++){p[size_t(i)*stride]=sum[0]/all|sum[1]/all<<8|sum[2]/all<<16;add(i-r,-1);add(i+r+1,1);}
        };
        for(int k=0;k<3;k++){
            for(int j=0;j<s.h;j++)pass(&s.px[size_t(j)*s.w],s.w,1);
            for(int i=0;i<s.w;i++)pass(&s.px[i],s.h,s.w);
        }
        return s;
    }
};
// frost: 0 clear, 1 only the blurred picture. bend and rim: how far and how wide the edge breaks the light.
// limit: no place of the glass gets brighter than this, so the letters stay readable; negative keeps it from getting darker.
// hollow: only the rim is a picture, the middle is really transparent and so never out of date.
struct Look {int blur;float frost,bend,rim;Color tint;float strength,limit;float shine;bool hollow=false;};
struct GlassMath {
    // Squeezes the brightness under the limit and leaves the hue alone: the glass is coloured by what lies behind it.
    static array<float,256> tones(float limit){
        array<float,256> out;const float room=limit<0?1+limit:limit;
        for(int i=0;i<256;i++){float v=(limit<0?255-i:i)/255.f;out[i]=!room||v<.004f?1:room*(1-expf(-v/room))/v;}
        return out;
    }
    // A large plate is shared between threads: a menu must open at once.
    template<class F>static void rows(int w,int h,F work){
        const int parts=size_t(w)*h<50000?1:clamp(int(thread::hardware_concurrency())/2,1,8);vector<thread> team;int from=0;
        try{for(int i=1;i<parts;i++){int to=h*i/parts;team.emplace_back(work,from,to);from=to;}}catch(const system_error&){}
        work(from,h);for(auto& t:team)t.join();
    }
    // How deep a point lies under the edge, and which way the edge looks. ax and ay count from the centre of the corner.
    static float depth(float ax,float ay,float r,bool round,float& nx,float& ny){
        nx=ny=0;
        if(ax>0&&ay>0){
            if(round){float len=sqrtf(ax*ax+ay*ay);nx=ax/len;ny=ay/len;return r-len;}
            float len=powf(powf(ax,2.5f)+powf(ay,2.5f),.4f);nx=powf(ax/len,1.5f);ny=powf(ay/len,1.5f);float g=sqrtf(nx*nx+ny*ny);nx/=g;ny/=g;return (r-len)/g;
        }
        if(ax>ay){nx=1;return r-ax;}
        ny=1;return r-ay;
    }
    // The light of the pointer on the rim: premultiplied white for the part {x,y,w,h} of a plate of W by H.
    static void glint(vector<uint32_t>& out,int x,int y,int w,int h,int W,int H,float r,float lx,float ly,float power,float k){
        out.assign(size_t(w)*h,0);r=min(r,min(W,H)/2.f);
        const float hw=W/2.f,hh=H/2.f,reach=170*k,band=min(15*k,min(hw,hh)),line=max(1.f,1.15f*k);const bool round=r>min(hw,hh)*.9f;
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            const float px=x+i+.5f,py=y+j+.5f,ax=abs(px-hw)-(hw-r),ay=abs(py-hh)-(hh-r);
            if(max(ax,ay)<r-band)continue;
            float f=1-((px-lx)*(px-lx)+(py-ly)*(py-ly))/(reach*reach);if(f<=0)continue;
            float nx,ny;const float d=depth(ax,ay,r,round,nx,ny);if(d>=band||d<=-.5f)continue;
            const float q=1-max(d,0.f)/band,edge=clamp(1-(d-line*.6f)/line,0.f,1.f);
            const float a=min(.92f,power*f*f*(.80f*edge+.30f*q*q*q))*clamp(d+.5f,0.f,1.f);
            out[size_t(j)*w+i]=uint32_t(a*255+.5f)*0x01010101u;
        }
    }
    // Premultiplied pixels of a rounded plate. x and y are its place on the screen.
    static void plate(vector<uint32_t>& out,Shot* from,int x,int y,int w,int h,float r,const Look& look,float k){
        out.assign(size_t(w)*h,0);r=min(r,min(w,h)/2.f);
        const float hw=w/2.f,hh=h/2.f,rim=max(2.f,min(look.rim*k,min(hw,hh))),bend=look.bend*k,line=max(1.f,1.15f*k);
        const Shot::Soft* soft=from?&from->blurred(max(1,int(look.blur*k))):nullptr;
        const float tint[]={float(look.tint&255),float(look.tint>>8&255),float(look.tint>>16&255)};
        const float strong=from?look.strength:max(look.strength,look.limit>0?.55f:look.limit<0?.72f:.24f);
        const auto tone=tones(look.limit);
        const bool round=r>min(hw,hh)*.9f; // a circle or a capsule; other corners flow into the sides
        auto sharpAt=[&](float a,float b,int ch){
            a=clamp(a-from->x,0.f,from->w-1.01f);b=clamp(b-from->y,0.f,from->h-1.01f);int i=int(a),j=int(b);float fa=a-i,fb=b-j;
            auto p=&from->px[size_t(j)*from->w+i];const int sh=ch*8;int nx=i+1<from->w,ny=j+1<from->h?from->w:0;
            return (p[0]>>sh&255)*(1-fa)*(1-fb)+(p[nx]>>sh&255)*fa*(1-fb)+(p[ny]>>sh&255)*(1-fa)*fb+(p[ny+nx]>>sh&255)*fa*fb;
        };
        auto softAt=[&](float a,float b,int ch){
            a=clamp((a-from->x+.5f)/soft->step-.5f,0.f,soft->w-1.01f);b=clamp((b-from->y+.5f)/soft->step-.5f,0.f,soft->h-1.01f);
            a=max(a,0.f);b=max(b,0.f);int i=int(a),j=int(b);float fa=a-i,fb=b-j;
            auto p=&soft->px[size_t(j)*soft->w+i];const int sh=ch*8;int nx=i+1<soft->w,ny=j+1<soft->h?soft->w:0;
            return (p[0]>>sh&255)*(1-fa)*(1-fb)+(p[nx]>>sh&255)*fa*(1-fb)+(p[ny]>>sh&255)*(1-fa)*fb+(p[ny+nx]>>sh&255)*fa*fb;
        };
        // All three colours of one place at once, for the flat middle.
        auto flatAt=[](const vector<uint32_t>& all,int width,int height,float a,float b,float* c){
            int i=int(a),j=int(b);float fa=a-i,fb=b-j;auto p=&all[size_t(j)*width+i];int nx=i+1<width,ny=j+1<height?width:0;
            const uint32_t p0=p[0],p1=p[nx],p2=p[ny],p3=p[ny+nx];
            for(int ch=0,sh=0;ch<3;ch++,sh+=8)c[ch]=(p0>>sh&255)*(1-fa)*(1-fb)+(p1>>sh&255)*fa*(1-fb)+(p2>>sh&255)*(1-fa)*fb+(p3>>sh&255)*fa*fb;
        };
        rows(w,h,[&](int top,int end){for(int j=top;j<end;j++)for(int i=0;i<w;i++){
            const float px=i+.5f-hw,py=j+.5f-hh,ax=abs(px)-(hw-r),ay=abs(py)-(hh-r);
            float nx,ny;const float d=depth(ax,ay,r,round,nx,ny);
            if(px<0)nx=-nx;
            if(py<0)ny=-ny;
            const float cover=clamp(d+.5f,0.f,1.f);if(cover<=0)continue;
            float shift=0,q=0;
            // The edge is a quarter of a circle in profile, so the light turns hardest at the very rim.
            if(d<rim){q=1-max(d,0.f)/rim;shift=bend*(1-sqrtf(max(0.f,1-q*q)));}
            const float sx=x+i-nx*shift,sy=y+j-ny*shift;
            float c[3];
            if(from){
                if(shift==0){
                    float s[3]{},m[3]{};
                    if(look.frost<1)flatAt(from->px,from->w,from->h,clamp(sx-from->x,0.f,from->w-1.01f),clamp(sy-from->y,0.f,from->h-1.01f),s);
                    if(look.frost>0)flatAt(soft->px,soft->w,soft->h,max(0.f,clamp((sx-from->x+.5f)/soft->step-.5f,0.f,soft->w-1.01f)),max(0.f,clamp((sy-from->y+.5f)/soft->step-.5f,0.f,soft->h-1.01f)),m);
                    for(int ch=0;ch<3;ch++)c[ch]=s[ch]+(m[ch]-s[ch])*look.frost;
                }else for(int ch=0;ch<3;ch++){
                    // Blue breaks a little more than red.
                    float extra=shift*(ch==0?.10f:ch==2?-.10f:0),a=sx-nx*extra,b=sy-ny*extra;
                    // Clear at the rim, where the light turns, and misty in the middle, where the letters are.
                    // At the very edge many points fall into one: small letters would break into coloured dots there.
                    const float crowd=bend/rim*q/sqrtf(max(.02f,1-q*q)),mist=max(look.frost*(1-.85f*q*q*q),clamp((crowd-.6f)/1.2f,0.f,1.f)),s=sharpAt(a,b,ch),m=softAt(a,b,ch);c[ch]=s+(m-s)*mist;
                }
                float gray=c[0]*.11f+c[1]*.59f+c[2]*.30f;
                // Pale colours come alive, strong ones stay: pushed further they would tear into spots.
                const float hi=max({c[0],c[1],c[2]}),lo=min({c[0],c[1],c[2]}),rich=1+.6f*(1-(hi-lo)/max(hi,40.f));
                for(auto& v:c)v=clamp(gray+(v-gray)*rich,0.f,255.f);
                if(look.limit){
                    float f=tone[clamp(int(gray),0,255)];f+=(1-f)*(look.limit<0?.15f:.4f)*q;
                    for(auto& v:c)v=look.limit<0?255-(255-v)*f:v*f;
                }
            }else c[0]=c[1]=c[2]=0;
            float body=from?1:strong;
            if(from&&look.hollow){
                float part=min(1.f,q*2.4f);part*=part*(3-2*part);body=1-(1-part)*(1-strong);
                for(int ch=0;ch<3;ch++)c[ch]=(c[ch]*part*(1-strong)+tint[ch]*strong)/body;
            }else if(from)for(int ch=0;ch<3;ch++)c[ch]+=(tint[ch]-c[ch])*strong;
            else for(int ch=0;ch<3;ch++)c[ch]=tint[ch];
            // Light comes from the upper left and leaves through the opposite corner. Between them the edge fades out.
            float light=0,dark=0;
            if(q>0){
                const float face=abs(nx*.55f+ny*.835f),along=(px/hw*.55f+py/hh*.835f)/1.385f;
                float lit=powf(abs(along),1.5f)*(along<0?1:.8f);
                if(d<line*1.6f){
                    float edge=clamp(1-(d-line*.5f)/line,0.f,1.f);
                    light=(.09f+.91f*lit)*(.4f+.6f*face*face)*edge;dark=.16f*(1-lit)*edge;
                }
                light+=lit*(.30f*q*q*q+.10f*q);dark+=(look.limit<0?.035f:.10f)*(1-lit)*q*q;
            }
            light=min(light*look.shine,.96f);
            float alpha=body+(1-body)*max(light,dark);
            uint32_t v=0;
            for(int ch=0;ch<3;ch++){
                float p=c[ch]*body;p*=1-dark;p+=((from?min(255.f,130+c[ch]*1.25f):255.f)*alpha-p)*(alpha>0?light/max(alpha,light):0); // the glare takes the colour of the place
                v|=uint32_t(clamp(p*cover,0.f,255.f)+.5f)<<(8*ch);
            }
            out[size_t(j)*w+i]=v|uint32_t(clamp(255*alpha*cover,0.f,255.f)+.5f)<<24;
        }});
    }
};
constexpr Look clearGlass{9,.85f,48,26,0x2c2c38,.12f,.54f,1};
constexpr Look dockGlass{3,.12f,56,32,0xffffff,.16f,0,1,true};
constexpr Look darkDock{3,.12f,56,32,0x14151f,.20f,0,1,true};
constexpr Look lightPanel{22,1,44,28,0xffffff,.28f,-.78f,1};
constexpr Look darkPanel{22,1,44,28,0x262834,.30f,.27f,.85f};
constexpr Look barGlass{7,.95f,22,14,0x1a1a22,.20f,.42f,.9f};
// How bright the picture is under a place of the canvas, or -1 when it is not known.
static float lightUnder(Canvas& c,Box b){
    auto s=c.behind.get();if(!s)return -1;
    Matrix m;c.rt->GetTransform(&m);const float k=m._11;float sum=0;int n=0;
    for(int j=0;j<4;j++)for(int i=0;i<12;i++){
        int x=int((b.x+b.w*(i+.5f)/12)*k+m._31)+c.originX-s->x,y=int((b.y+b.h*(j+.5f)/4)*k+m._32)+c.originY-s->y;
        if(x<0||y<0||x>=s->w||y>=s->h)continue;
        auto p=s->px[size_t(y)*s->w+x];sum+=(29*(p&255)+150*(p>>8&255)+77*(p>>16&255))/65280.f;n++;
    }
    return n?sum/n:-1;
}
static ID2D1Bitmap* pane(Canvas& c,int x,int y,int w,int h,float r,const Look& look,float k){
    auto from=c.behind.get();
    auto key=array<int,8>{x,y,w,h,int(r*10),look.blur*1000+int(look.strength*100),int(look.tint),int(from?from->id:0)};
    auto it=c.panes.find(key);
    if(it==c.panes.end()){
        if(c.panes.size()>48)c.dropPanes();
        vector<uint32_t> px;GlassMath::plate(px,from,x+c.originX,y+c.originY,w,h,r,look,k);
        ID2D1Bitmap* image=nullptr;auto format=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        if(FAILED(c.rt->CreateBitmap(D2D1::SizeU(w,h),px.data(),w*4,format,&image)))return nullptr;
        it=c.panes.emplace(key,image).first;
    }
    return it->second;
}
// The first plate of a drawing catches the light of the pointer. Under the contents, so that icons stay clean.
static void catchLight(Canvas& c,int x,int y,int w,int h,float r){
    if(c.plate.w>0)return;
    c.plate={float(x),float(y),float(w),float(h)};
    const auto& l=c.light;if(l.power<.01f)return;
    const float reach=170*l.unit;
    const int a=max(x,int(l.x-reach)),b=max(y,int(l.y-reach)),W=min(x+w,int(l.x+reach)+1)-a,H=min(y+h,int(l.y+reach)+1)-b;
    if(W<1||H<1)return;
    static vector<uint32_t> px;GlassMath::glint(px,a-x,b-y,W,H,w,h,r,l.x-x,l.y-y,l.power,l.unit);
    ID2D1Bitmap* image=nullptr;auto format=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
    if(FAILED(c.rt->CreateBitmap(D2D1::SizeU(W,H),px.data(),W*4,format,&image)))return;
    Matrix m;c.rt->GetTransform(&m);c.rt->SetTransform(Matrix::Identity());
    c.rt->DrawBitmap(image,D2D1::RectF(a,b,a+W,b+H),1,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    c.rt->SetTransform(m);drop(image);
}
// A plate of glass in the canvas. Without a picture behind it stays half transparent.
static void glassPlate(Canvas& c,Box b,float r,const Look& look){
    Matrix m;c.rt->GetTransform(&m);
    const float k=m._11;int x=lround(b.x*k+m._31),y=lround(b.y*k+m._32),w=lround(b.w*k),h=lround(b.h*k);
    if(w<2||h<2||w>6000||h>6000)return;
    auto image=pane(c,x,y,w,h,r*k,look,k);if(!image)return;
    c.rt->SetTransform(Matrix::Identity());
    c.rt->DrawBitmap(image,D2D1::RectF(x,y,x+w,y+h),1,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    c.rt->SetTransform(m);catchLight(c,x,y,w,h,r*k);
}
// The same plate made longer: the round ends keep their shape.
static void stretchPlate(Canvas& c,Box b,float r,const Look& look,Box rest){
    if(abs(b.w-rest.w)<.5f&&abs(b.h-rest.h)<.5f){glassPlate(c,rest,r,look);return;}
    Matrix m;c.rt->GetTransform(&m);
    int x=lround(rest.x+m._31),y=lround(rest.y+m._32),w=lround(rest.w),h=lround(rest.h);if(w<2||h<2||w>6000||h>6000)return;
    auto image=pane(c,x,y,w,h,r,look,1);if(!image)return;
    bool tall=h>w;float cap=min(float(tall?h:w)/2,r+4),from=tall?h:w,to=tall?b.h:b.w;
    for(auto [s0,s1,d0,d1]:{array{0.f,cap,0.f,cap},array{cap,from-cap,cap,to-cap},array{from-cap,from,to-cap,to}}){
        auto part=[&](float a,float z,float ox,float oy,float side){return tall?D2D1::RectF(ox,oy+a,ox+side,oy+z):D2D1::RectF(ox+a,oy,ox+z,oy+side);};
        c.rt->DrawBitmap(image,part(d0,d1,b.x,b.y,tall?w:h),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,part(s0,s1,0,0,tall?w:h));
    }
    catchLight(c,lround(b.x+m._31),lround(b.y+m._32),lround(b.w),lround(b.h),r);
}