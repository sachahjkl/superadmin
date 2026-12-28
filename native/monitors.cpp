#include "monitors.hpp"

#include <charconv>
#include <cstdio>

namespace office {
namespace {

constexpr Color base = rgb(0x101d20);
constexpr Color well = rgb(0x111f22);
constexpr Color row = rgb(0x192a2d);
constexpr Color chrome = rgb(0x223739);
constexpr Color edge = rgb(0x3e4747);
constexpr Color shadow = rgb(0x081315);
constexpr Color white = rgb(0xe4eeea);
constexpr Color muted = rgb(0xa6bcb9);
constexpr Color cyan = rgb(0x79d9e7);
constexpr Color mint = rgb(0x90dfb4);
constexpr Color amber = rgb(0xffbf62);
constexpr Color red = rgb(0xf49c92);

string_view firstOf(string_view value, string_view fallback) {
    return value.empty() ? fallback : value;
}

bool continuation(char c) {
    return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
}

size_t boundary(string_view value, size_t index) {
    while (index && index < value.size() && continuation(value[index])) --index;
    return index;
}

struct Canvas {
    const Type &type;
    Texture logo;
    float scale, x, y, w, h;

    Canvas(const ScreenFrame &frame, float minimumWidth, float maximumWidth, float height)
        : type(frame.type), logo(frame.logo),
          scale(std::min(frame.width / minimumWidth, frame.height / height)),
          w(std::min(frame.width / scale, maximumWidth)), h(height) {
        x = (frame.width - w * scale) * .5f;
        y = (frame.height - h * scale) * .5f;
    }

    Vector2 point(float left, float top) const { return {x + left * scale, y + top * scale}; }

    Rectangle rect(float left, float top, float width, float height) const {
        const auto start = point(left, top);
        return {start.x, start.y, width * scale, height * scale};
    }

    void fill(float left, float top, float width, float height, Color color) const {
        if (width > 0 && height > 0) DrawRectangleRec(rect(left, top, width, height), color);
    }

    void gradient(float left, float top, float width, float height, Color a, Color b) const {
        DrawRectangleGradientEx(rect(left, top, width, height), a, b, b, a);
    }

    void line(float x1, float y1, float x2, float y2, float thick, Color color) const {
        DrawLineEx(point(x1, y1), point(x2, y2), thick * scale, color);
    }

    void dot(float left, float top, float radius, Color color) const {
        DrawCircleV(point(left, top), radius * scale, color);
    }

    void frame(float left, float top, float width, float height, Color inside) const {
        fill(left, top, width, height, shadow);
        fill(left, top, width - 1, height - 1, edge);
        fill(left + 1, top + 1, width - 2, height - 2, inside);
    }

    float extent(Font font, const string &value, float size) const {
        return office::width(font, value, size * scale, .35f * scale) / scale;
    }

    size_t fit(Font font, string_view value, float size, float space) const {
        size_t low = 0, high = value.size();
        while (low < high) {
            const size_t middle = (low + high + 1) / 2;
            if (extent(font, string(value.substr(0, boundary(value, middle))), size) <= space) low = middle;
            else high = middle - 1;
        }
        return boundary(value, low);
    }

    void text(Font font, string_view raw, float left, float top, float space, float size, Color color,
              int align = -1) const {
        if (space <= 0 || raw.empty()) return;
        const auto limit = boundary(raw, std::min<size_t>(raw.size(), 384));
        string displayed(raw.substr(0, limit));
        for (char &c : displayed)
            if (static_cast<unsigned char>(c) < 32 || c == 127) c = ' ';
        float used = extent(font, displayed, size);
        if (used > space || limit != raw.size()) {
            const float reserve = extent(font, "...", size) + 1;
            if (reserve >= space) return;
            displayed.resize(fit(font, displayed, size, space - reserve));
            displayed += "...";
            used = extent(font, displayed, size);
        }
        if (align == 0) left += (space - used) * .5f;
        if (align > 0) left += space - used;
        const auto at = point(left, top);
        office::write(font, displayed, at.x, at.y, size * scale, color, .35f * scale);
    }

    void label(string_view value, float left, float top, float space, Color color = muted) const {
        text(type.mono, value, left, top, space, 12, color);
    }
};

enum class Icon { Terminal, File, Person, Flag, Picture, Shelf };

void icon(const Canvas &c, Icon kind, float x, float y, Color color, float scale = 1) {
    const auto box = [&](float left, float top, float width, float height) {
        c.fill(x + left * scale, y + top * scale, width * scale, height * scale, color);
    };
    const auto line = [&](float x1, float y1, float x2, float y2) {
        c.line(x + x1 * scale, y + y1 * scale, x + x2 * scale, y + y2 * scale, scale, color);
    };
    switch (kind) {
        case Icon::Terminal:
            box(0,0,16,1); box(0,1,1,12); box(15,1,1,12); box(0,12,16,1);
            line(4,4,7,6); line(7,6,4,8); box(8,8,4,1);
            break;
        case Icon::File:
            box(3,0,8,1); box(3,1,1,13); box(3,13,11,1); box(13,4,1,9);
            line(10,1,13,4); box(10,1,1,4); box(6,7,5,1); box(6,10,5,1);
            break;
        case Icon::Person:
            c.dot(x + 8 * scale, y + 4 * scale, 3 * scale, color);
            box(3,9,10,5); box(1,11,14,3);
            break;
        case Icon::Flag:
            box(2,0,2,14); box(4,1,10,7); box(4,6,12,2);
            break;
        case Icon::Picture:
            box(0,0,16,1); box(0,1,1,12); box(15,1,1,12); box(0,12,16,1);
            line(2,11,7,5); line(7,5,11,9); line(11,9,13,7);
            c.dot(x + 11 * scale, y + 4 * scale, scale, color);
            break;
        case Icon::Shelf:
            box(0,0,16,2); box(0,2,2,12); box(14,2,2,12); box(0,12,16,2);
            box(4,4,8,2); box(4,8,8,2);
            break;
    }
}

void company(const Canvas &c) {
    c.fill(0,0,131,48,rgb(0x172630));
    DrawTexturePro(c.logo,{0,0,float(c.logo.width),float(c.logo.height)},c.rect(9,5.4f,113,37.2f),{},0,WHITE);
}

void window(const Canvas &c, Rectangle r, string_view title, Icon symbol, Color tint,
            string_view tag = {}) {
    c.fill(r.x + 2,r.y + 3,r.width,r.height,shadow);
    c.frame(r.x,r.y,r.width,r.height,well);
    c.gradient(r.x + 1,r.y + 1,r.width - 2,27,rgb(0x30484a),chrome);
    icon(c,symbol,r.x + 10,r.y + 8,tint);
    c.text(c.type.bold,title,r.x + 34,r.y + 6,r.width - (tag.empty() ? 48 : 100),15,white);
    c.text(c.type.mono,tag,r.x + 37,r.y + 8,r.width - 47,11,tint,1);
}

void linkBadge(const Canvas &c, const Snapshot &s, float x, float y, float w) {
    const Color color = s.training ? cyan : s.online ? mint : amber;
    c.frame(x,y,w,24,base);
    c.dot(x + 12,y + 12,3,color);
    c.label(s.training ? "TRAINING" : s.online ? "CONNECTED" : "OFFLINE",x + 23,y + 5,w - 27,color);
}

void topBar(const Canvas &c, const Snapshot &s, string_view section) {
    c.gradient(0,0,c.w,48,rgb(0x2d4648),rgb(0x1b2e31));
    company(c);
    c.label(section,149,17,c.w - 296,cyan);
    linkBadge(c,s,c.w - 131,12,114);
}

void bottomBar(const Canvas &c, string_view left, string_view right) {
    c.fill(0,c.h - 30,c.w,30,chrome);
    c.label(left,17,c.h - 21,c.w * .58f - 19);
    c.text(c.type.mono,right,c.w * .58f,c.h - 21,c.w * .42f - 17,12,cyan,1);
}

void paragraph(const Canvas &c, string_view value, float x, float y, float space,
               float size, float step, int lines, Color color = white) {
    for (int i = 0; i < lines && !value.empty(); ++i) {
        while (!value.empty() && (value.front() == ' ' || value.front() == '\n')) value.remove_prefix(1);
        if (value.empty()) break;
        if (i == lines - 1) {
            c.text(c.type.regular,value,x,y,space,size,color);
            break;
        }
        const auto inspect = value.substr(0, boundary(value, std::min<size_t>(value.size(), 384)));
        const auto logical = inspect.substr(0, inspect.find('\n'));
        size_t length = c.fit(c.type.regular,logical,size,space - 2);
        if (length < logical.size()) {
            const auto word = logical.rfind(' ',length);
            if (word != string_view::npos && word > length / 2) length = word;
        }
        if (!length) break;
        c.text(c.type.regular,logical.substr(0,length),x,y,space,size,color);
        value.remove_prefix(length);
        y += step;
    }
}

string_view role(string_view line) {
    for (string_view name : {"Assistant", "Tool", "You", "Note"}) {
        if (line.starts_with(name) && line.substr(name.size()).starts_with(": ")) return name;
    }
    return {};
}

struct Entry { string_view name, value; };

struct Log {
    std::array<Entry, 3> entries{};
    size_t count = 0;
};

Log recentLog(const Person &p) {
    Log log;
    string_view tail = p.transcript;
    if (tail.size() > 4608) tail.remove_prefix(boundary(tail, tail.size() - 4608));
    while (!tail.empty() && log.count < log.entries.size()) {
        auto split = tail.rfind("\n\n");
        while (split != string_view::npos && role(tail.substr(split + 2)).empty()) {
            if (split == 0) { split = string_view::npos; break; }
            split = tail.rfind("\n\n",split - 1);
        }
        auto entry = split == string_view::npos ? tail : tail.substr(split + 2);
        const auto name = role(entry);
        if (!name.empty()) entry.remove_prefix(name.size() + 2);
        if (!entry.empty()) log.entries[log.count++] = {name, entry};
        if (split == string_view::npos) break;
        tail = tail.substr(0,split);
    }
    if (log.count == 0 && !p.last.empty()) log.entries[log.count++] = {"Latest", p.last};
    return log;
}

void activity(const Canvas &c, Rectangle r, const Person &p) {
    window(c,r,"Session activity",Icon::Terminal,mint);
    const auto log = recentLog(p);
    if (!log.count) {
        const float y = r.y + r.height * .45f;
        c.text(c.type.bold,"No transcript yet",r.x + 14,y,r.width - 28,21,white);
        return;
    }
    const size_t limit = r.height < 161 ? 1 : r.height < 252 ? 2 : log.entries.size();
    const size_t count = std::min(log.count,limit);
    const float top = r.y + 36;
    const float usable = r.height - 44;
    const float newest = count == 1 ? usable : count == 2 ? usable - std::max(40.0f,usable * .41f)
                                                        : usable * .45f;
    const float older = count == 1 ? 0 : (usable - newest) / (count - 1);
    float y = top;
    for (size_t i = count; i > 0; --i) {
        const auto &entry = log.entries[i - 1];
        const float h = i == 1 ? newest : older;
        const Color color = entry.name == "Tool" ? amber : entry.name == "You" ? cyan : mint;
        c.fill(r.x + 8,y,r.width - 16,h - 4,i == 1 ? row : rgb(0x152427));
        c.text(c.type.mono,firstOf(entry.name,"Transcript"),r.x + 17,y + 4,r.width - 34,15,color);
        paragraph(c,entry.value,r.x + 17,y + 24,r.width - 34,20,22,
                  std::max(1, static_cast<int>((h - 29) / 22)),white);
        y += h;
    }
}

string_view takeLine(string_view &source) {
    const size_t end = source.find('\n');
    const auto value = source.substr(0,end);
    source = end == string_view::npos ? string_view{} : source.substr(end + 1);
    return value.ends_with('\r') ? value.substr(0,value.size() - 1) : value;
}

int hunkLine(string_view value, char sign) {
    const size_t start = value.find(sign);
    if (start == string_view::npos) return 0;
    int number = 0;
    std::from_chars(value.data() + start + 1,value.data() + value.size(),number);
    return number;
}

void fileView(const Canvas &c, Rectangle r, const Person &p) {
    window(c,r,p.diff.empty() ? "Working folder" : "File changes",Icon::File,cyan);
    const float x = r.x + 8;
    const float w = r.width - 16;
    float y = r.y + 36;
    if (p.diff.empty()) {
        c.label("PROJECT",x + 6,y,w - 12);
        c.text(c.type.bold,firstOf(p.project,"Workspace"),x + 6,y + 17,w - 12,22,white);
        if (!p.directory.empty()) {
            c.fill(x,y + 49,w,27,row);
            c.text(c.type.mono,p.directory,x + 6,y + 55,w - 12,13,cyan);
        }
        return;
    }

    string_view remaining(p.diff.data(),boundary(p.diff,std::min<size_t>(p.diff.size(),4096)));
    const auto file = takeLine(remaining);
    c.fill(x,y,w,23,chrome);
    c.text(c.type.mono,file,x + 6,y + 2,w - 12,18,cyan);
    y += 27;
    int64_t old = 0, revised = 0;
    int visible = 0;
    for (int inspected = 0; inspected < 24 && !remaining.empty() && y + 21 < r.y + r.height - 3; ++inspected) {
        const auto line = takeLine(remaining);
        if (line.starts_with("diff --git ") || line.starts_with("index ") ||
            line.starts_with("--- ") || line.starts_with("+++ ") || line.starts_with("new file mode ") ||
            line.starts_with("deleted file mode ")) continue;
        if (line.empty() || (visible && !line.starts_with(' ') && !line.starts_with('+') &&
            !line.starts_with('-') && !line.starts_with('@') && !line.starts_with('\\'))) break;
        const bool hunk = line.starts_with("@@");
        const bool add = !hunk && line.starts_with('+');
        const bool remove = !hunk && line.starts_with('-');
        const Color tint = hunk ? cyan : add ? mint : remove ? red : muted;
        const Color background = hunk ? chrome : add ? rgb(0x222e2b) :
                                 remove ? rgb(0x2d2929) : visible % 2 ? row : well;
        c.fill(x,y,w,22,background);
        if (hunk) {
            old = hunkLine(line,'-');
            revised = hunkLine(line,'+');
            c.text(c.type.mono,line,x + 5,y + 2,w - 10,17,tint);
        } else {
            const int64_t number = remove ? old : revised;
            if (number > 0)
                c.text(c.type.mono,std::to_string(number),x + 3,y + 3,42,15,muted,1);
            c.text(c.type.mono,line,x + 52,y + 1,w - 57,18,tint);
            if (!line.starts_with('\\')) {
                if (!add && old > 0) ++old;
                if (!remove && revised > 0) ++revised;
            }
        }
        y += 22;
        ++visible;
    }
}

void imageView(const Canvas &c, Rectangle r, Texture2D texture) {
    window(c,r,"Image attachment",Icon::Picture,cyan,
           std::to_string(texture.width) + "x" + std::to_string(texture.height));
    const float availableW = r.width - 20;
    const float availableH = r.height - 47;
    const float scale = std::min(availableW / texture.width, availableH / texture.height);
    const float w = texture.width * scale, h = texture.height * scale;
    const float x = r.x + (r.width - w) * .5f, y = r.y + 37 + (availableH - h) * .5f;
    c.fill(r.x + 8,r.y + 35,r.width - 16,r.height - 43,shadow);
    c.frame(x - 1,y - 1,w + 2,h + 2,base);
    DrawTexturePro(texture,{0,0,float(texture.width),float(texture.height)},c.rect(x,y,w,h),{},0,WHITE);
}

string money(double cost) {
    char value[48];
    std::snprintf(value,sizeof(value),"$%.4f",cost);
    return value;
}

string_view sessionTitle(const Person &p) {
    return firstOf(p.title,firstOf(p.name,p.id));
}

string address(const Person &p) {
    if (p.slot < 0 || p.address == "Off duty") return p.address;
    string code = suiteAddress(p.slot);
    if (p.desk > 0) code += " / D" + std::to_string(p.desk);
    return code;
}

void desk(const ScreenFrame &f) {
    Canvas c(f,560,1040,432);
    topBar(c,f.snapshot,"OPERATIONS / WORKSTATION");
    const auto *person = f.snapshot.find(f.panel.person);
    if (!person) {
        window(c,{14,65,c.w - 28,320},"Workstation",Icon::Terminal,cyan);
        c.text(c.type.bold,"Session unavailable",32,139,c.w - 64,31,white);
        c.text(c.type.regular,firstOf(f.snapshot.connection,f.panel.person),32,181,c.w - 64,18,muted);
        bottomBar(c,"SESSION TERMINAL","OPEN DIRECTORY");
        return;
    }
    const auto &p = *person;
    const Request *request = p.requests.empty() ? nullptr : &p.requests.front();
    const bool requestShowsDuty = request &&
        p.duty == (request->permission ? Duty::Permission : Duty::Question);
    const Color state = ink(p.duty);
    c.gradient(0,48,c.w,87,rgb(0x1c3133),base);
    c.frame(15,63,45,46,rgb(0x294346));
    icon(c,Icon::Person,22,73,mint,1.9f);
    c.text(c.type.bold,sessionTitle(p),72,58,c.w - 248,28,white);
    string identity(firstOf(p.name,p.id));
    if (!p.agent.empty()) identity += "  /  " + p.agent;
    if (!p.model.empty()) identity += "  /  " + p.model;
    c.text(c.type.regular,identity,73,93,c.w - 247,16,muted);
    if (!requestShowsDuty) {
        c.frame(c.w - 157,62,142,32,well);
        c.dot(c.w - 143,78,3,state);
        c.text(c.type.bold,status(p.duty),c.w - 132,68,112,17,state);
    }
    c.text(c.type.mono,address(p),c.w - 162,requestShowsDuty ? 80 : 102,146,12,cyan,1);

    float top = 120;
    if (request) {
        c.fill(14,117,c.w - 28,53,rgb(0x2b2c28));
        icon(c,Icon::Flag,25,127,amber);
        c.label(request->permission ? "PERMISSION REQUIRED" : "QUESTION WAITING",50,123,159,amber);
        c.text(c.type.bold,firstOf(request->title,request->detail),220,120,c.w - 335,17,white);
        const string pending = std::to_string(p.requests.size()) + " PENDING";
        c.text(c.type.mono,pending,c.w - 111,124,83,12,amber,1);
        const auto detail = request->title.empty() || request->detail == request->title
            ? string_view(p.activity) : string_view(request->detail);
        c.text(c.type.regular,detail,50,146,c.w - 79,15,white);
        top = 180;
    } else if (!p.activity.empty()) {
        c.frame(14,117,c.w - 28,27,well);
        c.text(c.type.mono,"CURRENT TOOL",24,124,104,11,mint);
        c.text(c.type.mono,p.activity,136,122,c.w - 160,14,white);
        top = 153;
    }
    activity(c,{14,top,c.w-28,388-top},p);

    const string metrics = money(p.cost) + "  /  " + std::to_string(p.tokens) + " TOKENS";
    bottomBar(c,firstOf(p.project,firstOf(p.directory,f.snapshot.connection)),metrics);
}

void work(const ScreenFrame &f) {
    const auto *person=f.snapshot.find(f.panel.person);
    if (!person) return desk(f);
    Canvas c(f,560,1040,432);
    topBar(c,f.snapshot,"OPERATIONS / WORKSPACE");
    const Rectangle pane{14,61,c.w-28,328};
    if (f.image.id && f.image.width>0 && f.image.height>0) imageView(c,pane,f.image);
    else if (!person->diff.empty() || person->transcript.empty()) fileView(c,pane,*person);
    else {
        fileView(c,{14,61,c.w-28,127},*person);
        window(c,{14,198,c.w-28,191},"Latest output",Icon::Terminal,mint);
        const auto log=recentLog(*person);
        if (log.count) paragraph(c,log.entries[0].value,30,239,c.w-60,18,22,6,white);
    }
    bottomBar(c,sessionTitle(*person),address(*person));
}

constexpr Color navy = rgb(0x0b1524);
constexpr Color slate = rgb(0x1b2c40);
constexpr Color paper = rgb(0xf6f8fc);
constexpr Color silver = rgb(0xbccddd);

void seam(const Canvas &c, float y) {
    c.fill(0,y - 1,c.w,1,rgb(0x050a11));
    c.fill(0,y,c.w,1,rgb(0x384c61));
}

void commandWall(const ScreenFrame &f) {
    Canvas c(f,768,768,432);
    c.gradient(0,0,c.w,c.h,slate,navy);
    const auto &s = f.snapshot;
    const auto *person = s.online && !f.panel.person.empty() ? s.find(f.panel.person) : nullptr;
    if (!person) {
        const bool available = s.online && f.panel.person.empty();
        c.text(c.type.bold,"FS",0,108,c.w,100,rgb(0x627992),0);
        c.text(c.type.bold,!s.online ? "Offline" : available ? "Standby" : "Unavailable",
               24,228,c.w - 48,52,available ? silver : red,0);
        return;
    }

    const auto &p = *person;
    const Request *request = p.requests.empty() ? nullptr : &p.requests.front();
    const Duty duty = request ? (request->permission ? Duty::Permission : Duty::Question) : p.duty;
    const string_view state = duty == Duty::Testing ? "Testing" : status(duty);
    const Color tint = ink(duty);
    const auto title = sessionTitle(p);
    const auto project = firstOf(p.project,p.directory);
    c.fill(0,0,c.w,80,navy);
    c.fill(24,16,200,48,tint);
    c.text(c.type.bold,state,32,24,184,32,navy,0);
    c.text(c.type.mono,address(p),244,24,244,32,paper);
    if (project != title) c.text(c.type.bold,project,500,24,244,32,silver,1);
    seam(c,80);

    c.text(c.type.bold,title,24,100,720,60,paper);
    const auto subject = request ? string_view(request->title) : string_view(p.activity);
    const bool heading = !subject.empty() && subject != title && subject != state;
    if (heading) c.text(c.type.bold,subject,24,180,720,40,tint);

    string_view detail;
    if (request) {
        detail = request->detail;
        if (detail.empty() || detail == subject) detail = p.activity;
    } else {
        detail = p.last;
        if (detail.empty() || detail == subject || detail == title) {
            string_view patch(p.diff.data(),boundary(p.diff,std::min<size_t>(p.diff.size(),384)));
            detail = takeLine(patch);
            if (detail.empty()) detail = recentLog(p).entries[0].value;
        }
    }
    if (detail != subject && detail != title && detail != state)
        paragraph(c,detail,24,heading ? 236 : 180,720,40,44,heading ? 2 : 3,paper);

    c.fill(0,352,c.w,80,navy);
    seam(c,352);
    string identity;
    if (p.name != title) identity = p.name;
    if (!p.agent.empty() && p.agent != title && p.agent != p.name)
        identity += (identity.empty() ? "" : "  /  ") + p.agent;
    const string cost = p.cost > 0 ? money(p.cost) : string{};
    const float reserve = cost.empty() ? 0 : 192;
    c.text(c.type.bold,identity,24,376,636 - reserve,32,silver);
    c.text(c.type.mono,cost,488,376,172,28,mint,1);
    c.text(c.type.mono,std::to_string(f.panel.slot + 1),684,376,60,28,silver,1);
}

struct Queue {
    string_view title;
    const vector<string> &ids;
    Color tint;
};

bool inDepartment(const Person &p, string_view key) {
    return key.empty() || p.projectID == key || p.project == key || p.directory == key;
}

void directoryQueue(const Canvas &c, float x, float w, const Snapshot &s, const Queue &q,
                    string_view department) {
    c.fill(x,88,w,48,slate);
    const bool total = department.empty();
    c.text(c.type.bold,q.title,x + 8,96,w - (total ? 76 : 16),30,q.tint);
    if (total) c.text(c.type.mono,std::to_string(q.ids.size()),x + w - 64,100,56,24,paper,1);
    int shown = 0;
    const size_t inspect = std::min(q.ids.size(),size_t{24});
    for (size_t i = 0; i < inspect && shown < 3; ++i) {
        const Person *p = s.find(q.ids[i]);
        if (!p || !inDepartment(*p,department)) continue;
        const float y = 144 + shown * 96;
        const auto title = sessionTitle(*p);
        c.text(c.type.bold,title,x + 4,y,w - 8,28,paper);
        string_view info = status(p->duty);
        if (!p->requests.empty()) info = firstOf(p->requests.front().title,info);
        else if (department.empty() && p->duty != Duty::Failed) info = firstOf(p->project,info);
        if (info != title && info != q.title) c.text(c.type.regular,info,x + 4,y + 30,w - 8,20,silver);
        const auto code = address(*p);
        if (!code.empty()) {
            const float span = std::min(w - 8,c.extent(c.type.mono,code,24) + 20);
            c.fill(x + 4,y + 52,span,32,q.tint);
            c.text(c.type.mono,code,x + 8,y + 56,span - 8,24,navy,0);
        }
        ++shown;
    }
    if (!shown) {
        c.text(c.type.regular,inspect < q.ids.size() ? "No match in preview" : "None",
               x + 8,148,w - 16,22,silver);
    }
}

string_view departmentName(const Snapshot &s, string_view key) {
    if (key.empty()) return {};
    for (size_t i = 0; i < std::min(s.projects.size(),size_t{24}); ++i) {
        if (s.projects[i].id == key) return s.projects[i].label;
    }
    return key;
}

void directory(const ScreenFrame &f, bool department) {
    Canvas c(f,600,1150,432);
    const auto &s = f.snapshot;
    const auto *person = !f.panel.person.empty() ? f.snapshot.find(f.panel.person) : nullptr;
    const string_view filter = !department ? string_view{} :
        person ? firstOf(person->projectID,person->project) : string_view(f.panel.person);
    const auto name = person && department ? string_view(person->project) : departmentName(f.snapshot,filter);
    c.fill(0,0,c.w,c.h,navy);
    c.gradient(0,0,c.w,80,slate,navy);
    DrawTexturePro(c.logo,{0,0,float(c.logo.width),float(c.logo.height)},c.rect(16,20,120,40),{},0,WHITE);
    c.text(c.type.bold,department ? firstOf(name,"Department") : "Floor directory",
           148,16,c.w - 320,44,paper);
    c.text(c.type.bold,!s.online ? "Offline" : s.training ? "Training" : "Online",
           c.w - 164,24,148,28,s.online ? mint : red,1);
    seam(c,80);
    if (!s.online) {
        c.text(c.type.bold,s.connection,24,212,c.w - 48,36,silver,0);
        return;
    }
    const float w = (c.w - 48) / 3;
    const Queue queues[] = {
        {"Review",s.attention,amber},
        {"Active",s.working,mint},
        {"Standby",s.standby,cyan}
    };
    for (int i = 0; i < 3; ++i)
        directoryQueue(c,16 + i * (w + 8),w,s,queues[i],filter);
}

void signTop(const Canvas &c, string_view name, string_view unit, Color tint) {
    c.gradient(0,0,c.w,48,rgb(0x304446),chrome);
    company(c);
    c.text(c.type.bold,name,147,12,c.w - (unit.empty() ? 159 : 260),21,white);
    c.text(c.type.mono,unit,c.w - 110,18,93,13,tint,1);
}

void incident(const ScreenFrame &f) {
    Canvas c(f,890,890,300);
    c.gradient(0,0,890,300,rgb(0x182122),rgb(0x060b0d));
    char number[24];
    const int digits=std::snprintf(number,sizeof(number),"%04d",f.safeDays);
    constexpr int masks[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    const float pitch=830.f/digits;
    for (int i=0;i<digits;++i) {
        const float x=30+(i+.5f)*pitch, r=pitch*.33f;
        const int mask=masks[number[i]-'0'];
        c.fill(x-pitch*.48f,14,pitch*.96f,272,rgb(0x110f0d));
        auto segment=[&](int bit,float a,float b,float u,float v) {
            const float width=std::min(29.f,pitch*.16f);
            const bool lit=mask & (1<<bit);
            const float dx=a==u ? 0 : width*.5f, dy=b==v ? 0 : width*.5f;
            if (lit) c.line(x+a,b,x+u,v,width+18,{255,89,0,48});
            const Vector2 points[]={
                c.point(x+a-dx*.78f,b-dy*.78f),c.point(x+a-dy,b+dx),c.point(x+u-dy,v+dx),
                c.point(x+u+dx*.78f,v+dy*.78f),c.point(x+u+dy,v-dx),c.point(x+a+dy,b-dx)
            };
            DrawTriangleFan(points,6,lit ? rgb(0xffc42c) : rgb(0x322521));
        };
        segment(0,-r+16,42,r-16,42);
        segment(1,r,59,r,133);
        segment(2,r,167,r,241);
        segment(3,-r+16,258,r-16,258);
        segment(4,-r,167,-r,241);
        segment(5,-r,59,-r,133);
        segment(6,-r+16,150,r-16,150);
    }
}

double shiftSeconds(double seconds) {
    return std::isfinite(seconds) && seconds >= 0 ? seconds : 0;
}

void clock(const ScreenFrame &f) {
    Canvas c(f,430,1050,432);
    signTop(c,"BUILDING CLOCK","",mint);
    const double seconds = shiftSeconds(f.seconds);
    const int cycle = static_cast<int>(std::fmod(seconds,86400));
    char digital[16];
    std::snprintf(digital,sizeof(digital),"%02d:%02d:%02d",cycle / 3600,cycle / 60 % 60,cycle % 60);
    const bool stacked = c.w < 560;
    const float cx = stacked ? c.w * .5f : c.w * .26f;
    const float cy = stacked ? 159 : 227;
    const float radius = stacked ? 91 : 142;
    c.dot(cx,cy,radius + 5,shadow);
    c.dot(cx,cy,radius,edge);
    c.dot(cx,cy,radius - 3,well);
    const auto radial = [&](float distance, float angle) {
        return Vector2{cx + distance * std::sin(angle),cy - distance * std::cos(angle)};
    };
    for (int i = 0; i < 60; ++i) {
        const float angle = 2 * PI * i / 60;
        const bool major = i % 5 == 0;
        const auto a = radial(radius - (major ? 15 : 9),angle);
        const auto b = radial(radius - 5,angle);
        c.line(a.x,a.y,b.x,b.y,major ? 2 : 1,major ? muted : edge);
    }
    for (int i = 0; i < 4; ++i) {
        const auto a = radial(radius - (stacked ? 28 : 35),i * PI * .5f);
        c.text(c.type.mono,i == 0 ? "12" : std::to_string(i * 3),a.x - 17,a.y - 8,34,16,white,0);
    }
    const auto hand = [&](double period, float length, float thickness, Color tint) {
        const auto at = radial(length,2 * PI * std::fmod(seconds,period) / period);
        c.line(cx,cy,at.x,at.y,thickness,tint);
    };
    hand(43200,radius * .44f,6,white);
    hand(3600,radius * .66f,4,mint);
    hand(60,radius * .82f,1.6f,amber);
    c.dot(cx,cy,5,amber);

    const float x = stacked ? 24 : c.w * .51f;
    const float w = c.w - x - 24;
    const float y = stacked ? 268 : 163;
    c.frame(x,y,w,102,well);
    c.label("LOCAL TIME",x + 13,y + 12,w - 26,mint);
    const float digits = std::clamp((w - 26) / 5.2f,25.0f,54.0f);
    c.text(c.type.mono,digital,x + 13,y + 34,w - 26,digits,white,0);
    bottomBar(c,"FACILITIES / TIME SERVICE","HH:MM:SS");
}

void vending(const ScreenFrame &f) {
    Canvas c(f,416,780,432);
    signTop(c,"PETTY CASH & CARRY","CANTEEN",amber);
    c.text(c.type.bold,"Snack directory",18,63,c.w - 36,36,white);
    const char *names[] = {"Alibi Wafers", "Audit Nuts", "Deadline Crunch"};
    const char *captions[] = {"A plausible snack.", "Contains traces of procedure.", "Best served before the deadline."};
    const Color accents[] = {amber,cyan,mint};
    for (int i = 0; i < 3; ++i) {
        const float y = 116 + i * 87;
        c.frame(18,y,c.w - 36,77,row);
        c.frame(27,y + 10,62,56,well);
        icon(c,Icon::Shelf,45,y + 23,accents[i],1.6f);
        c.text(c.type.bold,names[i],106,y + 12,c.w - 138,23,white);
        c.text(c.type.regular,captions[i],106,y + 42,c.w - 138,16,muted);
    }
    bottomBar(c,"TOP TO BOTTOM","NO EXPENSE FORM");
}

void exitSign(const ScreenFrame &f) {
    Canvas c(f,500,1300,256);
    c.fill(0,0,c.w,c.h,rgb(0x1b2b26));
    c.fill(32,44,116,132,rgb(0x101e1b));
    c.fill(58,62,46,87,mint);
    c.dot(95,108,3,rgb(0x101e1b));
    c.fill(52,151,72,5,muted);
    const float space = c.w - 195;
    c.text(c.type.bold,"EXIT",177,32,space,115,white);
    c.text(c.type.mono,"KEEP PASSAGE CLEAR",181,175,space,21,mint);
}

void news(const ScreenFrame &f) {
    Canvas c(f,570,1500,268);
    signTop(c,"DISPATCH BULLETIN","INTERNAL",cyan);
    const auto &s = f.snapshot;
    const double seconds = shiftSeconds(f.seconds);
    const int slide = static_cast<int>(std::fmod(seconds / 7,3));
    const vector<string> &queue = slide == 0 ? s.attention : slide == 1 ? s.working : s.standby;
    const Color color = slide == 0 ? amber : slide == 1 ? mint : cyan;
    const string_view category = slide == 0 ? "NEEDS REVIEW" : slide == 1 ? "ACTIVE WORK" : "STANDBY";
    const auto *p = queue.empty() ? nullptr : s.find(queue.front());
    const Icon symbol = slide == 0 ? Icon::Flag : slide == 1 ? Icon::Terminal : Icon::Person;
    icon(c,symbol,37,77,color);
    c.label(category,61,78,c.w - 99,color);
    const string_view heading = p ? sessionTitle(*p) : queue.empty() ? "No entries" : "Directory preview unavailable";
    c.text(c.type.bold,heading,37,103,c.w - 74,37,white);
    string footer;
    if (p) {
        footer = address(*p);
        if (!p->project.empty()) footer += (footer.empty() ? "" : "  /  ") + p->project;
        c.text(c.type.regular,p->requests.empty() ? status(p->duty) :
               firstOf(p->requests.front().title,status(p->duty)),38,154,c.w - 76,21,muted);
    } else {
        c.text(c.type.regular,s.connection,38,154,c.w - 76,21,muted);
    }
    c.label(footer,38,188,c.w - 76,color);
    bottomBar(c,firstOf(s.connection,"OFFICE DISPATCH"),"FLOOR DIRECTORY / ATRIUM");
}

} // namespace

void paintScreen(const ScreenFrame &frame) {
    if (frame.width <= 0 || frame.height <= 0) return;
    ClearBackground(base);
    switch (frame.panel.content) {
        case Display::Desk: desk(frame); break;
        case Display::Command: commandWall(frame); break;
        case Display::Work: work(frame); break;
        case Display::Directory: directory(frame,false); break;
        case Display::Department: directory(frame,true); break;
        case Display::Incident: incident(frame); break;
        case Display::Clock: clock(frame); break;
        case Display::Vending: vending(frame); break;
        case Display::Exit: exitSign(frame); break;
        case Display::News: news(frame); break;
    }
}

} // namespace office
