#include "bitgui/hud_control.hpp"
#include <algorithm>
#include <cmath>

namespace bitgui {
namespace {
constexpr Color panel{.09f,.12f,.16f,.94f}, ink{.85f,.94f,.98f}, accent{.22f,.93f,1}, track{.35f,.4f,.46f};
constexpr int padding = CalloutPanel::textInset, arrowSpace = 22, touchHeight = 32;

void disclosureArrow(Canvas& c, CalloutRow box) {
    const int center = box.y + box.height/2;
    for (int i=0; i<5; ++i) {
        c.rect(box.x+box.width-10-i,center+i,2,2,accent);
        c.rect(box.x+box.width-10-i,center-i,2,2,accent);
    }
}
}
void HudControl::background(Canvas& c) const { c.rect(box.x,box.y,box.width,box.height,panel); }
bool HudControl::label(Canvas& c, std::string_view text, int center, bool accented, bool enabled) const {
    bool clipped;
    drawBdfLine(c,text,box.x+padding,box.x+box.width-padding,
                center-(c.font().ascent-c.font().descent)/2,!enabled ? Color{.51f,.55f,.59f} : accented ? accent : ink,&clipped);
    return clipped;
}
void HudControl::button(Canvas& c, std::string_view text) const {
    background(c);
    const bool clipped = label(c,text,box.y+box.height/2);
    c.tooltip(box.x,box.y,box.width,box.height,clipped ? text : std::string_view{});
}
CalloutRow HudControl::readout(Canvas& c, CalloutRow band, std::string_view text, std::string_view hint,
                               bool accented, bool action, CalloutAnchor anchor) {
    const int inset = padding + (action ? arrowSpace : padding);
    const int height = std::max(action ? touchHeight : 0, c.font().ascent + c.font().descent + padding);
    if (text.empty() || band.width <= inset || band.height < height) return {};
    const int width = std::min(band.width, measureBdfLine(c.font(), text) + inset);
    const int dx = anchor == CalloutAnchor::right ? band.width-width :
                   anchor == CalloutAnchor::center ? (band.width-width)/2 : 0;
    CalloutRow bounds{band.x+dx, band.y, width, height};
    const HudControl control(bounds);
    if (action) control.disclosure(c,text,hint,accented);
    else control.choice(c,text,false,accented,true,hint);
    return bounds;
}
CalloutRow HudControl::readoutColumn(Canvas& c, CalloutRow area, std::initializer_list<Field> fields) {
    constexpr int gap = 2;
    const auto& font = c.font();
    const int height = std::max(touchHeight,font.ascent+font.descent+padding);
    int labelWidth = 0, valueWidth = 0;
    for (const auto& field : fields) {
        if (field.action) *field.action = {};
        labelWidth = std::max(labelWidth,measureBdfLine(font,field.label));
        valueWidth = std::max(valueWidth,measureBdfLine(font,field.value)+(field.action ? arrowSpace : padding));
    }
    const int valueX = area.x + padding + labelWidth + padding;
    const int right = std::min(area.x+area.width,valueX+valueWidth);
    const int top = area.y + area.height;
    CalloutRow column{area.x,top,right-area.x,0};
    for (const auto& field : fields) {
        const int y = column.y - height - (column.height ? gap : 0);
        const int end = right - (field.action ? arrowSpace : padding);
        if (y < area.y || end <= valueX) break;
        const CalloutRow row{area.x,y,column.width,height};
        HudControl(row).background(c);
        const int baseline = y + height/2 - (font.ascent-font.descent)/2;
        drawBdfLine(c,field.label,row.x+padding,valueX,baseline,ink);
        bool clipped;
        drawBdfLine(c,field.value,valueX,end,baseline,ink,&clipped);
        if (field.action) {
            disclosureArrow(c,row);
            *field.action = row;
        }
        c.tooltip(row.x,y,row.width,height,clipped && field.hint.empty() ? field.value : field.hint);
        column.y = y;
        column.height = top-y;
    }
    return column.height ? column : CalloutRow{};
}

void HudControl::disclosure(Canvas& c, std::string_view text, std::string_view hint, bool accented) const {
    background(c);
    const int center = box.y + box.height/2;
    const int baseline = center - (c.font().ascent-c.font().descent)/2;
    drawBdfLine(c,text,box.x+padding,box.x+box.width-arrowSpace,baseline,accented ? accent : ink);
    disclosureArrow(c,box);
    c.tooltip(box.x,box.y,box.width,box.height,hint);
}
void HudControl::choice(Canvas& c, std::string_view text, bool highlighted, bool accented,
                        bool enabled, std::string_view hint) const {
    background(c);
    const bool clipped = label(c,text,box.y+box.height/2,accented,enabled);
    c.tooltip(box.x,box.y,box.width,box.height,hint.empty() && clipped ? text : hint);
    if (enabled && highlighted) c.rect(box.x,box.y+2,3,box.height-4,accent);
}
void HudControl::closeButton(Canvas& c, std::string_view hint) const {
    background(c);
    const int x = box.x + box.width/2, y = box.y + box.height/2;
    const int r = std::min(box.width,box.height)/6;
    c.line(x-r,y-r,x+r,y+r,2,ink);
    c.line(x-r,y+r,x+r,y-r,2,ink);
    c.tooltip(box.x,box.y,box.width,box.height,hint);
}
void HudControl::toggle(Canvas& c, std::string_view text, bool on, std::string_view hint) const {
    background(c);
    const bool clipped = label(c,text,box.y+box.height/2);
    c.tooltip(box.x,box.y,box.width,box.height,hint.empty() && clipped ? text : hint);
    const int x=box.x+box.width-28, y=box.y+box.height/2;
    c.rect(x,y-4,20,8,on ? accent : track);
    c.rect(x+(on ? 12 : 0),y-6,8,12,ink);
}
int HudControl::sliderIndex(int x, int count) const {
    const int span=std::max(1,box.width-2*padding-1);
    return int(std::lround(double(std::clamp(x-box.x-padding,0,span))*std::max(0,count-1)/span));
}
void HudControl::slider(Canvas& c, std::string_view text, int index, int count, std::string_view hint) const {
    background(c);
    const bool clipped = label(c,text,box.y+box.height*2/3);
    if (hint.empty() || hint == text) hint = clipped ? text : std::string_view{};
    c.tooltip(box.x,box.y,box.width,box.height,hint);
    const int left=box.x+padding, span=std::max(1,box.width-2*padding-1), y=box.y+box.height/4;
    c.rect(left,y,span+1,2,track);
    for (int i=0;i<count;++i) {
        const int x=left+int(std::lround(double(i)*span/std::max(1,count-1)));
        c.rect(x-1,y-2,3,6,ink);
        if (i==index) c.rect(x-3,y-4,7,10,accent);
    }
}
}
