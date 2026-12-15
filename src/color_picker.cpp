#include "bitgui/color_picker.hpp"
#include "bitgui/overlay_text.hpp"
#include <algorithm>
#include <cmath>

namespace bitgui {

namespace {
constexpr const char* actions[] = {"Use","Store","Clear","Apply","Cancel"};
constexpr int actionCount = int(std::size(actions));
struct Panel {
    int w, left, track, length;
    explicit Panel(int width) : w(std::max(1,std::min(352,width-16))), left((width-w)/2),
        track(left+32), length(std::max(1,w-48)) {}
};

Swatch fromHsv(const std::array<float,3>& hsv, float alpha) {
    auto channel = [&](float offset) {
        const float k = std::fmod(hsv[0]*6+offset,6.f);
        return hsv[2]*(1-hsv[1]*std::clamp(std::min(k,4-k),0.f,1.f));
    };
    return {channel(5),channel(3),channel(1),alpha};
}
}

ColorPicker::ColorPicker(PickerValue initial, const ColorPalette& colors)
    : value(initial), projectPalette(&colors) {
    if (initial.components != 3 && initial.components != 4)
        throw std::invalid_argument("A color needs three or four components");
    const auto empty = std::find(colors.begin(),colors.end(),std::nullopt);
    if (empty != colors.end()) slot = static_cast<size_t>(empty-colors.begin());
    readRgb();
}

void ColorPicker::readRgb() {
    const float r=std::clamp(value.values[0],0.f,1.f);
    const float g=std::clamp(value.values[1],0.f,1.f);
    const float b=std::clamp(value.values[2],0.f,1.f);
    const float v=std::max({r,g,b}), delta=v-std::min({r,g,b});
    hsv[2]=v;
    if (v>0) hsv[1]=delta/v;
    if (delta>0) {
        const float sector=v==r ? (g-b)/delta : v==g ? 2+(b-r)/delta : 4+(r-g)/delta;
        hsv[0]=(sector<0 ? sector+6 : sector)/6;
    }
}

void ColorPicker::recall() {
    const auto& swatch=projectPalette->at(slot);
    if (!swatch) return;
    std::copy_n(swatch->begin(),value.components,value.values.begin());
    readRgb();
}

float ColorPicker::current() const {
    return useHsv && channel<3 ? hsv[channel] : value.values[channel];
}

void ColorPicker::adjust(float component) {
    component=std::clamp(component,0.f,1.f);
    if (useHsv && channel<3) {
        hsv[channel]=component;
        value.values=fromHsv(hsv,value.values[3]);
    } else {
        value.values[channel]=component;
        if (channel<3) readRgb();
    }
}

void ColorPicker::draw(bitgui::Canvas& canvas, int width, int height) const {
    const auto& font = canvas.font();
    const Panel panel(width);
    const int line=font.ascent+font.descent+8;
    const int rows=value.components+4, top=(height+rows*line)/2, bottom=top-rows*line;
    auto rect = [&](int x, int y, int w, int h, float r, float g, float b) {
        canvas.rect(x, y, w, h, {r, g, b});
    };
    constexpr bitgui::Color ink{.85f, .94f, .96f};
    rect(panel.left,top-rows*line,panel.w,rows*line,.08f,.10f,.13f);
    auto label=[&](const char* text,int row) {
        drawBdfLine(canvas,text,panel.left+8,panel.left+panel.w-8,top-row*line-font.ascent-4, ink);
    };
    canvas.tooltip(panel.left,bottom,panel.w,rows*line,{});
    canvas.tooltip(panel.left,top-line,panel.w/3,line,"Hue, saturation and value");
    canvas.tooltip(panel.left+panel.w/3,top-line,panel.w/3,line,"Red, green and blue");
    label(useHsv ? "[HSV]" : " HSV ",0);
    drawBdfLine(canvas,useHsv ? " RGB " : "[RGB]",panel.left+panel.w/3,panel.left+2*panel.w/3,top-font.ascent-4, ink);
    rect(panel.left+panel.w-48,top-line+4,32,line-8,value.values[0],value.values[1],value.values[2]);
    const char* rgbLabels[]={"R","G","B","A"};
    const char* hsvLabels[]={"H","S","V","A"};
    for (int c=0;c<value.components;++c) {
        const char* hsvNames[]={"Hue","Saturation","Value","Alpha"}, *rgbNames[]={"Red","Green","Blue","Alpha"};
        canvas.tooltip(panel.left,top-(c+2)*line,panel.w,line,useHsv?hsvNames[c]:rgbNames[c]);
        label(useHsv ? hsvLabels[c] : rgbLabels[c],c+1);
        const int y=top-(c+2)*line+3;
        if (c==channel) rect(panel.track-2,y-2,panel.length+4,line-2,.65f,.93f,.97f);
        const int steps=std::min(panel.length,48);
        for (int i=0;i<steps;++i) {
            auto rgb=value.values;
            const float t=float(i)/std::max(1,steps-1);
            if (c==3) {
                const float bg=(i/4)%2 ? .3f : .65f;
                for (int j=0;j<3;++j) rgb[j]=bg+(rgb[j]-bg)*t;
            } else if (useHsv) {
                auto gradient=hsv;
                gradient[c]=t;
                if (c==0) gradient={t,1,1};
                rgb=fromHsv(gradient,1);
            } else rgb[c]=t;
            const int x=panel.length*i/steps;
            rect(panel.track+x,y,panel.length*(i+1)/steps-x,line-6,rgb[0],rgb[1],rgb[2]);
        }
        const int x=panel.track+int(std::lround(std::clamp(useHsv && c<3 ? hsv[c] : value.values[c],0.f,1.f)*(panel.length-1)));
        rect(x-1,y,3,line-6,0,0,0);
        rect(x,y,1,line-6,1,1,1);
    }
    const auto title="Project palette  "+std::to_string(slot+1);
    label(title.c_str(),value.components+1);
    const int y=bottom+line+3;
    const auto& palette=*projectPalette;
    const int count=static_cast<int>(palette.size());
    for (int i=0;i<count;++i) {
        const int x=panel.left+panel.w*i/count, w=panel.w*(i+1)/count-panel.w*i/count;
        canvas.tooltip(x,y,w,line-6,"Select palette slot "+std::to_string(i+1));
        const float edge=i==int(slot) ? (channel==value.components ? 1.f : .7f) : .27f;
        rect(x+1,y,std::max(1,w-2),line-6,edge,edge,edge);
        const Swatch color=palette[i].value_or(Swatch{.12f,.13f,.16f,1});
        rect(x+3,y+2,std::max(1,w-6),line-10,color[0],color[1],color[2]);
        if (palette[i] && color[3]<1) {
            const float alpha=std::clamp(color[3],0.f,1.f);
            const int length=std::max(1,w-6);
            rect(x+3,y+2,length,2,.24f,.24f,.24f);
            rect(x+3,y+2,int(std::lround(length*alpha)),2,.9f,.9f,.9f);
        }
        if (!palette[i]) rect(x+w/2-2,y+(line-6)/2,4,1,.5f,.5f,.5f);
    }
    const char* descriptions[]={"Use selected swatch","Store current color in slot","Clear selected slot","Apply color (Enter)","Discard color changes (Esc)"};
    for (int i=0; i<actionCount; ++i) {
        const int left=panel.left+panel.w*i/actionCount, right=panel.left+panel.w*(i+1)/actionCount;
        canvas.tooltip(left,bottom,right-left,line,descriptions[i]);
        drawBdfLine(canvas,actions[i],left+4,right,bottom+font.descent+4, ink);
    }
}

ColorPicker::Action ColorPicker::press(int x,int y,const bitgui::BdfFont& font,int width,int height) {
    const Panel panel(width);
    const int line=font.ascent+font.descent+8, top=(height+(value.components+4)*line)/2;
    if (x<panel.left || x>=panel.left+panel.w || y>=top) return Action::none;
    const int row=(top-1-y)/line-1;
    if (row==-1 && x<panel.left+2*panel.w/3) useHsv=x<panel.left+panel.w/3;
    else if (row==value.components+1) {
        channel=value.components;
        slot=(x-panel.left)*projectPalette->size()/panel.w;
    } else if (row==value.components+2) {
        switch (((x-panel.left+1)*actionCount-1)/panel.w) {
        case 0: recall(); break;
        case 1: return Action::store;
        case 2: return Action::clear;
        case 3: return Action::apply;
        case 4: return Action::cancel;
        }
    } else if (row>=0 && row<value.components) {
        channel=row;
        dragging=x>=panel.track && x<panel.track+panel.length;
        drag(x,width);
    }
    return Action::none;
}

void ColorPicker::drag(int x,int width) {
    if (!dragging) return;
    const Panel panel(width);
    adjust(float(x-panel.track)/std::max(1,panel.length-1));
}

ColorPicker::Action ColorPicker::key(SDL_Keycode key) {
    if (key==SDLK_ESCAPE) return Action::cancel;
    if (key==SDLK_RETURN || key==SDLK_KP_ENTER) return Action::apply;
    const int rows=value.components+1;
    if (key==SDLK_M) useHsv=!useHsv;
    else if (key==SDLK_DOWN || key==SDLK_TAB) channel=(channel+1)%rows;
    else if (key==SDLK_UP) channel=(channel+rows-1)%rows;
    else if (key==SDLK_LEFT || key==SDLK_RIGHT) {
        const int step=key==SDLK_RIGHT ? 1 : -1;
        if (channel==value.components)
            slot=(int(slot)+step+int(projectPalette->size()))%int(projectPalette->size());
        else if (useHsv && channel==0) {
            float hue=current()+step/360.f;
            adjust(hue-std::floor(hue));
        } else adjust(current()+step/255.f);
    } else if (key==SDLK_SPACE) recall();
    else if (key==SDLK_S) return Action::store;
    else if (key==SDLK_DELETE) return Action::clear;
    return Action::none;
}

} // namespace bitgui
