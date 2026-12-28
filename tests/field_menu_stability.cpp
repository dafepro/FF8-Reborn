#define GEO_TEST
#include "../src/geometry.cpp"

using namespace geo;

static Op sprite(float x,float y,float w,float h,bool hand=false){
    Op op{};op.target=4;op.mode=GL_TRIANGLES;
    auto& s=op.state;s.projection[0]=2.f/640;s.viewport[2]=640;s.viewport[3]=480;
    s.texture[0].id=2;s.texture[0].enabled=true;
    for(int c:{0,1,3,0,3,2}){
        auto& v=op.vertices.emplace_back();
        v.p[0]=x+((c&1)?w:0);v.p[1]=y+((c&2)?h:0);v.p[2]=.0015f;v.p[3]=1;
        v.uv[0][0]=(hand?.8125f:.5f)+((c&1)?.0625f:0);
        v.uv[0][1]=(hand?0:.25f)+((c&2)?.0625f:0);
        if(engine_layout==&engine_layouts[1]){
            v.uv[0][0]=.5f+v.uv[0][0]/2;v.uv[0][1]/=2;
        }
    }
    return op;
}
static Frame page(int w,int h,int length){
    Frame f;f.w=w;f.h=h;f.mode=6;
    // One dynamic help row of adjacent glyphs and its selector.
    for(int x=0;x<length;x+=16)f.ops.push_back(sprite(104+x,100,std::min(16,length-x),24));
    f.ops.push_back(sprite(64,96,40,32,true));
    resolve_menu_layout(f,Frame{});
    return f;
}
static WideView::Bounds placed(const WideView& view,const Op& op){
    std::vector<Vertex> moved;
    const Vertex* q=view.menu_layout(op,op.vertices.data(),moved);
    WideView::Bounds box{};
    demand(WideView::flat_rect(q,box),"each menu sprite stays rectangular");
    return box;
}
static void submenus(int w,int h){
    Frame main=page(w,h,160);
    main.ops.push_back(sprite(38,28,564,420)); // window, widened as one unit
    const WideView original(main,true);
    const auto panel=placed(original,main.ops.back());
    const auto label=placed(original,main.ops.front());
    auto same=[&](Frame& f,const Frame& previous){
        resolve_menu_layout(f,previous);
        const WideView v(f,true);
        demand(v.menu&&v.menu_stretch==original.menu_stretch&&v.menu_squeeze==original.menu_squeeze&&
               v.menu_y==original.menu_y&&v.outer_height==original.outer_height&&v.outer_width==original.outer_width,
               "opening or dismissing a submenu cannot resize the menu");
        if(!f.ops.empty()&&f.ops.front().target){
            const auto current=placed(v,f.ops[main.ops.size()-1]);
            demand(current.l==panel.l&&current.r==panel.r&&current.t==panel.t&&current.b==panel.b&&
                   placed(v,f.ops.front()).l==label.l,"unchanged panels and labels stay put");
        }
    };
    auto item=main;
    item.ops.push_back(sprite(12,16,40,32)); // an icon, not a hand
    same(item,main);
    auto arrange=item;
    arrange.ops.push_back(sprite(600,454,16,24));
    arrange.ops.push_back(sprite(616,454,16,24));
    arrange.ops.push_back(sprite(8,4,16,24));
    arrange.ops.push_back(sprite(24,4,16,24));
    for(size_t i=item.ops.size();i<item.ops.size()+2;++i){
        auto& s=arrange.ops[i].state;s.scissor_on=true;s.scissor[2]=640;s.scissor[3]=480;
    }
    same(arrange,item);
    const WideView view(arrange,true);
    for(size_t i=item.ops.size();i<arrange.ops.size();i+=2){
        auto a=placed(view,arrange.ops[i]),b=placed(view,arrange.ops[i+1]);
        demand(a.l>=320-320/view.menu_squeeze-.001f&&b.r<=320+320/view.menu_squeeze+.001f&&
               a.t>=arrange.menu_top&&a.b<=arrange.menu_bottom&&a.r==b.l&&a.t==b.t,
               "edge glyphs stay on screen and retain spacing");
    }
    if(view.menu_stretch==1)
        demand(view.outer_height<=h&&std::abs(view.outer_width*3-view.outer_height*4)<=4,
               "a narrow window keeps the complete proportional menu canvas");
    auto scroll=arrange;
    auto row=sprite(60,0,16,24);
    row.state.scissor_on=true;row.state.scissor[1]=80;row.state.scissor[2]=640;row.state.scissor[3]=320;
    scroll.ops.push_back(row);
    same(scroll,arrange);
    demand(placed(WideView(scroll,true),scroll.ops.back()).t==0,"scrolled-out row stays out");
    Frame copy;copy.mode=0;copy.w=w;copy.h=h;
    auto& end=copy.ops.emplace_back();end.vertices.resize(6);end.mode=GL_TRIANGLES;
    const int native=int(std::lround(h*4./3));
    end.state.viewport[0]=(w-native)/2;end.state.viewport[2]=native;end.state.viewport[3]=h;
    same(copy,scroll);
    auto back=item;same(back,copy);
    auto closed=main;same(closed,back);
    auto direct=arrange;same(direct,Frame{});
    display_settings.wide_menus=false;
    demand(!WideView(arrange,true).menu,"native menu preference wins");
    display_settings.wide_menus=true;
}
static void overwrite(int w,int h,bool opening){
    Frame f;f.w=w;f.h=h;f.mode=opening?1:6;
    f.ops={sprite(72,152,240,24),sprite(72,236,240,24),sprite(32,232,40,32,true)};
    if(opening){
        f.ops.push_back(sprite(450,28,150,44));
        f.ops.push_back(sprite(50,74,540,52));
    }
    auto& copy=f.ops.emplace_back();copy.mode=GL_TRIANGLES;copy.vertices.resize(6);
    const int nw=int(std::lround(h*4./3)),vp[]={(w-nw)/2,0,nw,h};
    std::copy_n(vp,4,copy.state.viewport);
    resolve_menu_layout(f,Frame{});
    demand(f.layout()==6&&(f.opening==Frame::Opening::save_menu)==opening,"save page classification");
    WideView original(f,true);
    const float first=placed(original,f.ops[0]).l,second=placed(original,f.ops[1]).l;
    // Choose slot two. The foreground confirmation text overlaps slot one.
    auto modal=f;
    modal.ops[2]=sprite(204,202,40,32,true);
    auto question=sprite(244,156,208,24);
    for(auto& v:question.vertices)v.p[2]=.00106452f;
    modal.ops.insert(modal.ops.end()-1,question);
    resolve_menu_layout(modal,f);WideView during(modal,true);
    demand(placed(during,modal.ops[0]).l==first&&placed(during,modal.ops[1]).l==second,
           "overwrite prompt cannot move either save slot");
    demand(std::abs(placed(during,modal.ops[modal.ops.size()-2]).l-(320-76*during.menu_stretch))<.001f,
           "prompt keeps its own anchor above the saved games");
    auto again=f;resolve_menu_layout(again,modal);WideView closed(again,true);
    demand(placed(closed,again.ops[0]).l==first&&closed.menu_y==original.menu_y,
           "dismissing the prompt preserves the first slot");
}
static void verify(int w,int h){
    overwrite(w,h,false);overwrite(w,h,true);
    Frame base=page(w,h,319);
    WideView ref(base,true);
    demand(ref.menu_stretch>1,"exercise stretched page");
    const float left=placed(ref,base.ops.front()).l;
    for(int length:{48,319,320,321,456}){
        auto f=page(w,h,length);
        WideView view(f,true);
        const auto hand=placed(view,f.ops.back());
        demand(std::abs(hand.r-left)<.001f,"hand follows label anchor");
        for(size_t i=0;i+1<f.ops.size();++i)
            demand(std::abs(placed(view,f.ops[i]).l-(left+16*i))<.001f,"help text keeps its left edge and spacing");
    }
    auto old=base;
    for(int y:{16,424,100}){
        auto f=base;f.ops.back()=sprite(12,float(y),40,32,true);
        resolve_menu_layout(f,old);WideView view(f,true);
        demand(view.menu_stretch==ref.menu_stretch&&view.menu_y==ref.menu_y&&
               view.outer_height==ref.outer_height&&placed(view,f.ops.front()).l==left,
               "selector travel leaves the page fit unchanged");
        const auto hand=placed(view,f.ops.back());
        demand(hand.l>=320-320/view.menu_squeeze-.001f&&hand.t>=f.menu_top&&hand.b<=f.menu_bottom,
               "the edge selector stays visible");
        old=std::move(f);
    }
    submenus(w,h);
    auto clipped=base;
    clipped.ops[1].state.scissor[0]=110;
    WideView disabled(clipped,true);
    demand(std::abs(placed(disabled,clipped.ops[1]).l-left-16)<.001f,"disabled scissor values cannot separate glyphs");
    auto& s=clipped.ops[1].state;s.scissor_on=true;s.scissor[2]=200;s.scissor[3]=480;
    WideView enabled_clip(clipped,true);
    demand(placed(enabled_clip,clipped.ops[1]).l>left+16,"active list clipping isolates the list");
    demand(placed(WideView(base,false),base.ops.front()).l==104,"native layout is unchanged");
}
int main(){
    for(auto& edition:engine_layouts){
        engine_layout=&edition;
        verify(1280,800);verify(1920,1080);verify(2560,1080);
        submenus(1440,1000);submenus(1429,1000);submenus(1360,1000);submenus(1280,960);
    }
    std::puts("Menu bounds, help text, selector placement and list clipping OK");
}
