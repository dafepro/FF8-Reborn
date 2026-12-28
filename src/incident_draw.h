#pragma once

// Included inside retro_panel_draw. Keep the caret in view even on a small
// screen. The bitmap font may substitute a glyph, but the saved text is UTF-8.
static void draw_notes(Canvas& c,int right,int bottom){
    using namespace incident_report;
    const auto& d=draft;
    const int top=52,x=14,width=right-x-6;
    const int visible_lines=std::max(1,(bottom-top)/14);
    c.stepped_box(9,top-3,right-9,bottom-top+6,track);
    if(d.text.empty())c.label(L"Type what happened, or leave this blank.",x+4,top,right-4,top+14,0,muted);
    // Record line starts and the insertion point in one pass.
    std::vector<size_t> lines{0};
    int pen=0,cx=0,cy=0;
    for(size_t i=0;i<=d.text.size();++i){
        const int advance=i<d.text.size()?glyph(d.text[i]).advance:0;
        int needed=advance;
        if(i&&d.text[i-1]==L' '&&advance&&d.text[i]!=L' '&&d.text[i]!=L'\n'){
            for(size_t j=i+1;j<d.text.size()&&d.text[j]!=L' '&&d.text[j]!=L'\n'&&needed<=width;++j)
                needed+=glyph(d.text[j]).advance;
        }
        if(i&&(d.text[i-1]==L'\n'||(advance&&d.text[i]!=L'\n'&&pen+needed>width))){
            lines.push_back(i);pen=0;
        }
        if(i==d.caret){cx=pen;cy=int(lines.size())-1;}
        pen+=advance;
    }
    const int first=std::max(0,cy-visible_lines+1);
    for(int row=first;row<int(lines.size())&&row<first+visible_lines;++row){
        size_t end=row+1<int(lines.size())?lines[row+1]:d.text.size();
        if(end>lines[row]&&d.text[end-1]==L'\n')--end;
        const int y=top+(row-first)*14;
        c.label(d.text.substr(lines[row],end-lines[row]).c_str(),x,y,right-3,y+14,0,ink);
        if(typing()&&cy==row)c.box(x+cx-1,y+1,x+cx,y+13,mint);
    }
}
static void draw_report(Canvas& c){
    using namespace incident_report;
    const auto& d=draft;
    const int w=c.width,h=c.height,right=w-10,footer=h-40;
    c.window(0,0,w,22,true,false);
    c.label(L"Local bug report",10,0,right,22,0,ink);
    wchar_t time[48]{};
    swprintf(time,std::size(time),L"Menu opened at %02d:%02d:%02d",d.when.wHour,d.when.wMinute,d.when.wSecond);
    c.label(time,120,0,right,22,0,mint,true);
    c.window(0,footer,w,40,false,false);
    if(d.view==complete){
        c.window(0,26,w,footer-30,false,false);
        c.label(L"Saved on this device",10,32,right,49,0,mint);
        c.label(L"%LOCALAPPDATA%\\FF8-Reborn\\BugReports",10,52,right,68,0,ink);
        const auto name=d.folder.substr(d.folder.find_last_of(L'\\')+1);
        c.label(name.c_str(),10,69,right,86,0,ink);
        std::wstring files=L"report.txt";
        if(d.include_picture)files+=L"    scene.bmp";
        if(d.include_save)files+=L"    "+d.disk.name;
        c.label(files.c_str(),10,89,right,106,0,muted);
        row_label(c,save,d.option,footer-48,18,L"Open folder",nullptr,right);
        row_label(c,cancel,d.option,footer-30,18,L"Back to Reborn",nullptr,right);
        c.paragraph(d.error?d.error:L"Nothing was sent. Enter / A selects an option. Esc / B goes back.",
                    10,footer+6,right,2,d.error?warning:ink);
        return;
    }
    const int controls=footer-91;
    c.window(0,26,w,controls-30,false,false);
    const auto count=std::to_wstring(d.text.size())+L" / "+std::to_wstring(limit);
    row_label(c,note,d.option,30,17,L"What happened?",count.c_str(),right,ink,d.text.size()==limit?warning:mint);
    draw_notes(c,right,controls-12);
    c.window(0,controls,w,87,false,false);
    const auto toggle=[](bool enabled){return enabled?L"On":L"Off";};
    row_label(c,picture,d.option,controls+5,18,L"Screenshot",d.has_picture?toggle(d.include_picture):L"Unavailable",
              right,d.has_picture?ink:muted,d.has_picture?mint:muted);
    auto label=incident_save::label(d.disk);
    if(const auto ext=label.find(".ff8");ext!=std::string::npos)label.erase(ext,4);
    const std::wstring slot=L"Attach save    "+std::wstring(label.begin(),label.end());
    row_label(c,checkpoint,d.option,controls+23,18,slot.c_str(),d.disk.name.empty()?nullptr:toggle(d.include_save),
              right,d.disk.name.empty()?muted:ink,mint);
    c.box(10,controls+43,right,controls+44,muted);
    row_label(c,save,d.option,controls+46,18,L"Save report",L"Local only",right,ink,mint);
    row_label(c,cancel,d.option,controls+64,18,L"Cancel",nullptr,right);
    const auto hint=d.error?d.error:
        d.option==note?L"Enter / A selects Save report. Use Up or Down for options. Shift+Enter adds a line. Ctrl+V pastes.":
        d.option==picture?L"Enter / A toggles the image captured just before the Reborn menu appeared.":
        d.option==checkpoint?L"Enter / A adds a copy of the latest manual save. It may be from an earlier scene.":
        d.option==save?L"Enter / A saves your notes, game details and selected files on this device. Nothing is sent.":
        L"Enter / A discards your notes and returns to Reborn.";
    c.paragraph(hint,10,footer+6,right,2,d.error?warning:ink);
}
