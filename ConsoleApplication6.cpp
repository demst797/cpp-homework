// ============================================================
//  豆香小馆 —— Win32 原生图形版（无需第三方库）
//  编译: cl /std:c++17 /EHsc /utf-8 coffee_tycoon_win32.cpp user32.lib gdi32.lib
// ============================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX

#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <random>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <fstream>

#ifdef _MSC_VER
#pragma execution_character_set("utf-8")
#pragma warning(disable: 28251)   // 某些 SDK 头文件对 wWinMain 的 SAL 批注与标准写法不一致
#endif

using namespace std;

static mt19937 rng(random_device{}());
double rnd(double a, double b) { uniform_real_distribution<double> d(a, b); return d(rng); }
int rndi(int a, int b) { uniform_int_distribution<int> d(a, b); return d(rng); }
template <class T> T clampv(T v, T a, T b) { return (std::max)(a, (std::min)(v, b)); }

wstring ToW(const string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

string money(double v) {
    bool neg = v < 0;
    long long n = (long long)llround(fabs(v));
    string s = to_string(n), out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i > 0 && (s.size() - i) % 3 == 0) out += ",";
        out += s[i];
    }
    return (neg ? "-" : "") + out + "元";
}

// ============================ 数据 ============================

const map<string, string> ING_NAME = { {"beans", "咖啡豆"}, {"milk", "牛奶"}, {"sugar", "糖浆"} };
const map<string, double> BASE_PRICE = { {"beans", 5}, {"milk", 4}, {"sugar", 2} };

struct Drink {
    string name;
    double base;
    map<string, int> cost;
    double time, pop;
    int unlock;
};
const vector<Drink> DRINKS = {
    {"美式咖啡", 25, {{"beans", 1}}, 1.1, 1.00, 1},
    {"拿铁", 36, {{"beans", 1}, {"milk", 1}}, 1.5, 1.15, 3},
    {"卡布奇诺", 42, {{"beans", 1}, {"milk", 1}, {"sugar", 1}}, 1.7, 1.25, 6},
    {"摩卡", 50, {{"beans", 1}, {"milk", 1}, {"sugar", 2}}, 2.0, 1.35, 10},
    {"招牌特调", 65, {{"beans", 2}, {"milk", 1}, {"sugar", 1}}, 2.3, 1.50, 15}
};

struct EventDef {
    string title, desc;
    double traffic, bean, milk, speed, cash, rep;
    int days;
    EventDef(string t, string d, double tr = 1, double b = 1, double mi = 1,
        double sp = 1, double ca = 0, double re = 0, int dy = 1)
        : title(t), desc(d), traffic(tr), bean(b), milk(mi), speed(sp),
        cash(ca), rep(re), days(dy) {
    }
};
const vector<EventDef> EVENTS = {
    {"网红探店", "美食博主今天来探店，客流提升 50%！", 1.5, 1, 1, 1, 0, 0, 1},
    {"雨天", "街上行人稀少，客流减少 30%。", 0.7, 1, 1, 1, 0, 0, 1},
    {"社区市集", "广场举办市集，客流 +40%。", 1.4, 1, 1, 1, 0, 0, 1},
    {"豆商促销", "咖啡豆今日采购价降低 40%。", 1, 0.6, 1, 1, 0, 0, 1},
    {"隔壁新店", "竞争对手开业，未来 3 天客流 -20%。", 0.8, 1, 1, 1, 0, 0, 3},
    {"榜单推荐", "被点评网站推荐，口碑 +6。", 1, 1, 1, 1, 0, 6, 1},
    {"咖啡机故障", "维修花费 350元，今日制作速度降低 20%。", 1, 1, 1, 0.8, -350, 0, 1},
    {"熟客送花", "老顾客送来一束花，口碑 +3。", 1, 1, 1, 1, 0, 3, 1},
    {"奶价上涨", "牛奶采购价今日上涨 50%。", 1, 1, 1.5, 1, 0, 0, 1},
    {"平静的一天", "天气不错，一切照常。", 1, 1, 1, 1, 0, 0, 1}
};

struct Mod {
    double traffic = 1, speed = 1, factor = 1;
    string priceKey, label;
    int expiry = 0;
};
struct TodayEvent { string title, desc; double cash = 0, rep = 0; };

struct Game {
    int day = 1, staff = 2, decor = 1;
    double cash = 3000, rep = 50;
    map<string, int> inv;
    map<string, double> prices;
    vector<Mod> mods;
    vector<TodayEvent> events;
    string lastEvent;
    double totalRevenue = 0, totalProfit = 0;
    int served = 0, lost = 0;
    Game() {
        inv["beans"] = 26; inv["milk"] = 20; inv["sugar"] = 18;
        for (const auto& d : DRINKS) prices[d.name] = d.base;
    }
};

double trafficMult(const Game& g) { double v = 1; for (auto& m : g.mods) v *= m.traffic; return v; }
double speedMult(const Game& g) { double v = 1; for (auto& m : g.mods) v *= m.speed; return v; }
double ingPrice(const Game& g, const string& k) {
    double p = BASE_PRICE.at(k);
    for (auto& m : g.mods) if (m.priceKey == k) p *= m.factor;
    return p;
}
int estimateTraffic(const Game& g) {
    return (max)(4, (int)llround((9 + g.rep * .16 + g.decor * 2.5) * trafficMult(g)));
}
double fixedCost(const Game& g) { return 60 + g.decor * 20 + g.staff * 70; }
double decorCost(const Game& g) {
    static const int c[] = { 0, 1200, 2600, 4500, 7000 };
    return g.decor >= 5 ? 0 : c[g.decor];
}
bool unlocked(const Game& g, const Drink& d) { return g.day >= d.unlock; }
double demandFactor(const Game& g, const Drink& d) {
    return clampv(1.5 - .5 * (g.prices.at(d.name) / d.base), .55, 1.35);
}
double costValue(const Game& g, const Drink& d) {
    double s = 0;
    for (auto& c : d.cost) s += ingPrice(g, c.first) * c.second;
    return s;
}
bool hasIngredients(const Game& g, const Drink& d) {
    for (auto& c : d.cost) if (g.inv.at(c.first) < c.second) return false;
    return true;
}
int pickDrink(const Game& g) {
    vector<int> idx; vector<double> w; double sum = 0;
    for (size_t i = 0; i < DRINKS.size(); ++i) {
        if (!unlocked(g, DRINKS[i]) || !hasIngredients(g, DRINKS[i])) continue;
        idx.push_back((int)i); w.push_back(DRINKS[i].pop * demandFactor(g, DRINKS[i]));
        sum += w.back();
    }
    if (idx.empty()) return -1;
    double r = rnd(0, sum);
    for (size_t i = 0; i < idx.size(); ++i) { r -= w[i]; if (r <= 0) return idx[i]; }
    return idx.back();
}

void prepareDay(Game& g) {
    vector<Mod> keep;
    for (auto& m : g.mods) if (m.expiry > g.day) keep.push_back(m);
    g.mods = keep; g.events.clear();
    if (g.day > 1) {
        vector<const EventDef*> pool;
        for (auto& e : EVENTS) if (e.title != g.lastEvent) pool.push_back(&e);
        const EventDef& e = *pool[rndi(0, (int)pool.size() - 1)];
        g.lastEvent = e.title;
        if (e.traffic != 1) { Mod m; m.traffic = e.traffic; m.expiry = g.day + e.days; m.label = e.title; g.mods.push_back(m); }
        if (e.bean != 1) { Mod m; m.priceKey = "beans"; m.factor = e.bean; m.expiry = g.day + 1; g.mods.push_back(m); }
        if (e.milk != 1) { Mod m; m.priceKey = "milk"; m.factor = e.milk; m.expiry = g.day + 1; g.mods.push_back(m); }
        if (e.speed != 1) { Mod m; m.speed = e.speed; m.expiry = g.day + 1; m.label = e.title; g.mods.push_back(m); }
        TodayEvent te; te.title = e.title; te.desc = e.desc; te.cash = e.cash; te.rep = e.rep;
        if (e.cash) g.cash += e.cash;
        if (e.rep) g.rep = clampv(g.rep + e.rep, 0.0, 100.0);
        g.events.push_back(te);
    }
    if (g.events.empty()) {
        TodayEvent te; te.title = "平静的一天"; te.desc = "天气不错，一切照常。";
        g.events.push_back(te);
    }
}

// ============================ 营业状态 ============================

struct Customer {
    int id = 0, drink = -1;
    double patience = 0, maxPatience = 1;
    bool queued = false;
    RECT rc = { 0, 0, 0, 0 };
};
struct Order {
    int drink = -1, custId = 0;
    map<string, int> cost;
    double costVal = 0, progress = 0;
};
struct ShiftState {
    double elapsed = 0, duration = 36, nextSpawn = .5;
    int total = 0, spawned = 0, nextId = 1;
    vector<Customer> customers;
    vector<Order> orders;
    double revenue = 0, tips = 0, ingredientCost = 0, repDelta = 0;
    int served = 0, lost = 0;
};

struct SettleInfo {
    double revenue = 0, tips = 0, ingredientCost = 0, salary = 0, rent = 0, eventCash = 0, profit = 0;
    int served = 0, lost = 0;
    double repDelta = 0;
};

enum ScreenKind { SC_START, SC_PREP, SC_SHIFT, SC_SETTLE, SC_END };

struct Button {
    int id = 0;
    RECT rc = { 0, 0, 0, 0 };
    string text;
    bool enabled = true;
};

static HWND g_hwnd = nullptr;
static HFONT g_font = nullptr, g_fontBig = nullptr, g_fontSmall = nullptr;
static ScreenKind g_screen = SC_START;
static Game g;
static ShiftState sh;
static SettleInfo st;
static vector<Button> g_buttons;
static int g_score = 0;
static bool g_success = false, g_bankrupt = false;

const int WND_W = 980, WND_H = 700;

enum {
    ID_START = 1, ID_OPEN, ID_RESTOCK,
    ID_BUY_BEANS, ID_BUY_MILK, ID_BUY_SUGAR,
    ID_PRICE_BASE = 100, ID_HIRE = 200, ID_FIRE, ID_DECOR,
    ID_EARLY_CLOSE = 300, ID_NEXT, ID_RESTART
};

void AddButton(int id, int x, int y, int w, int h, const string& text, bool enabled = true) {
    Button b;
    b.id = id; b.rc = { x, y, x + w, y + h }; b.text = text; b.enabled = enabled;
    g_buttons.push_back(b);
}

void SetScreen(ScreenKind s) {
    g_screen = s;
    g_buttons.clear();
    switch (s) {
    case SC_START:
        AddButton(ID_START, WND_W / 2 - 100, 470, 200, 50, "开始经营");
        break;
    case SC_PREP: {
        int x = 30, y = 165;
        AddButton(ID_BUY_BEANS, x + 400, y, 66, 26, "+5");
        AddButton(ID_BUY_MILK, x + 400, y + 32, 66, 26, "+5");
        AddButton(ID_BUY_SUGAR, x + 400, y + 64, 66, 26, "+5");
        AddButton(ID_RESTOCK, x + 260, y + 100, 206, 28, "一键补货");
        for (size_t i = 0; i < DRINKS.size(); ++i) {
            int ry = y + 150 + (int)i * 36;
            AddButton(ID_PRICE_BASE + (int)i * 2, x + 400, ry, 30, 26, "-", true);
            AddButton(ID_PRICE_BASE + (int)i * 2 + 1, x + 436, ry, 30, 26, "+", true);
        }
        int sy = y + 150 + 5 * 36 + 12;
        AddButton(ID_HIRE, x + 300, sy, 66, 28, "+雇");
        AddButton(ID_FIRE, x + 374, sy, 66, 28, "-雇");
        AddButton(ID_DECOR, x + 300, sy + 36, 140, 28, "升级装修");
        AddButton(ID_OPEN, 665, 620, 285, 50, "开门营业 →");
        break;
    }
    case SC_SHIFT:
        AddButton(ID_EARLY_CLOSE, 810, 620, 140, 50, "提前打烊");
        break;
    case SC_SETTLE:
        AddButton(ID_NEXT, WND_W / 2 - 110, 600, 220, 50, "继续");
        break;
    case SC_END:
        AddButton(ID_RESTART, WND_W / 2 - 110, 600, 220, 50, "再经营一家");
        break;
    }
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

// ============================ 绘制 ============================

void DrawTextAt(HDC hdc, int x, int y, const string& s, HFONT font, COLORREF color) {
    SelectObject(hdc, font);
    SetTextColor(hdc, color);
    SetBkMode(hdc, TRANSPARENT);
    wstring w = ToW(s);
    TextOutW(hdc, x, y, w.c_str(), (int)w.size());
}

void FillBox(HDC hdc, int x, int y, int w, int h, COLORREF fill, COLORREF line) {
    RECT rc = { x, y, x + w, y + h };
    HBRUSH br = CreateSolidBrush(fill);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
    if (line != fill) {
        HBRUSH old = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        HPEN pen = CreatePen(PS_SOLID, 1, line);
        HPEN oldpen = (HPEN)SelectObject(hdc, pen);
        Rectangle(hdc, x, y, x + w, y + h);
        SelectObject(hdc, oldpen);
        SelectObject(hdc, old);
        DeleteObject(pen);
    }
}

void DrawButton(HDC hdc, const Button& b) {
    COLORREF fill = b.enabled ? RGB(201, 123, 74) : RGB(210, 205, 198);
    COLORREF line = b.enabled ? RGB(168, 95, 52) : RGB(180, 175, 170);
    FillBox(hdc, b.rc.left, b.rc.top, b.rc.right - b.rc.left, b.rc.bottom - b.rc.top, fill, line);
    string t = b.text;
    int tw = (int)t.size() * 10;
    DrawTextAt(hdc, b.rc.left + (b.rc.right - b.rc.left - tw) / 2,
        b.rc.top + 5, t, g_font, RGB(255, 255, 255));
}

void DrawBar(HDC hdc, int x, int y, int w, int h, double pct, COLORREF color) {
    FillBox(hdc, x, y, w, h, RGB(240, 228, 214), RGB(240, 228, 214));
    int fw = (int)(w * clampv(pct, 0.0, 1.0));
    if (fw > 0) FillBox(hdc, x, y, fw, h, color, color);
}

void DrawHeader(HDC hdc) {
    FillBox(hdc, 0, 0, WND_W, 70, RGB(255, 247, 236), RGB(235, 220, 201));
    string s = "第 " + to_string(g.day) + " / 30 天     现金 " + money(g.cash) +
        "     口碑 " + to_string((int)llround(g.rep)) +
        "     店员 " + to_string(g.staff) + "     装修 Lv." + to_string(g.decor);
    DrawTextAt(hdc, 24, 22, s, g_fontBig, RGB(111, 78, 55));
}

void DrawStart(HDC hdc) {
    DrawTextAt(hdc, WND_W / 2 - 160, 140, "豆香小馆", g_fontBig, RGB(111, 78, 55));
    DrawTextAt(hdc, WND_W / 2 - 220, 205, "30 天，从一个小柜台到街角的人气咖啡馆", g_font, RGB(139, 117, 104));
    DrawTextAt(hdc, 180, 270, "1. 早晨采购原料、调整定价、雇人装修，为客流做准备。", g_font, RGB(62, 46, 37));
    DrawTextAt(hdc, 180, 310, "2. 营业时点击顾客接单，耐心耗尽会流失并扣口碑。", g_font, RGB(62, 46, 37));
    DrawTextAt(hdc, 180, 350, "3. 每晚结算收支，30 天后现金 ≥ 8,000元 且口碑 ≥ 75 通关。", g_font, RGB(62, 46, 37));
    DrawTextAt(hdc, WND_W / 2 - 150, 415, "鼠标点击操作，祝你生意兴隆！", g_font, RGB(201, 123, 74));
    for (auto& b : g_buttons) DrawButton(hdc, b);
}

void DrawPrep(HDC hdc) {
    DrawHeader(hdc);
    FillBox(hdc, 20, 85, 620, 520, RGB(255, 253, 249), RGB(235, 220, 201));
    FillBox(hdc, 655, 85, 305, 520, RGB(255, 253, 249), RGB(235, 220, 201));

    DrawTextAt(hdc, 35, 95, "晨间准备", g_fontBig, RGB(111, 78, 55));
    DrawTextAt(hdc, 35, 140, "原料库存", g_font, RGB(62, 46, 37));
    int i = 0;
    for (auto& kv : ING_NAME) {
        string s = kv.second + " " + to_string(g.inv.at(kv.first)) + "份  (" +
            money(ingPrice(g, kv.first)) + "/份)";
        DrawTextAt(hdc, 35, 165 + i * 32, s, g_font, RGB(62, 46, 37));
        ++i;
    }
    DrawTextAt(hdc, 35, 275, "菜单定价（+2 / -2 元）", g_font, RGB(62, 46, 37));
    for (size_t k = 0; k < DRINKS.size(); ++k) {
        const Drink& d = DRINKS[k];
        int ry = 300 + (int)k * 36;
        string s;
        if (!unlocked(g, d)) s = "[锁] " + d.name + "  第" + to_string(d.unlock) + "天解锁";
        else s = d.name + "  " + money(g.prices.at(d.name)) + "  利润 " +
            money(g.prices.at(d.name) - costValue(g, d));
        DrawTextAt(hdc, 35, ry, s, g_font, unlocked(g, d) ? RGB(62, 46, 37) : RGB(160, 150, 140));
    }
    int sy = 300 + 5 * 36 + 10;
    DrawTextAt(hdc, 35, sy, "咖啡师 " + to_string(g.staff) + " 人  装修 Lv." + to_string(g.decor),
        g_font, RGB(62, 46, 37));

    DrawTextAt(hdc, 670, 95, "今日预报", g_fontBig, RGB(111, 78, 55));
    DrawTextAt(hdc, 670, 140, "预估客流: 约 " + to_string(estimateTraffic(g)) + " 位", g_font, RGB(62, 46, 37));
    DrawTextAt(hdc, 670, 175, "固定支出: " + money(fixedCost(g)), g_font, RGB(62, 46, 37));
    int ey = 220;
    for (auto& e : g.events) {
        DrawTextAt(hdc, 670, ey, "【" + e.title + "】", g_font, RGB(201, 123, 74));
        ey += 26;
        DrawTextAt(hdc, 670, ey, e.desc, g_fontSmall, RGB(139, 117, 104));
        ey += 42;
    }
    DrawTextAt(hdc, 670, 410, "目标: 8,000元 / 口碑75", g_fontSmall, RGB(62, 46, 37));
    DrawTextAt(hdc, 670, 445, "当前 " + money(g.cash) + " / " + to_string((int)llround(g.rep)),
        g_font, RGB(76, 138, 107));

    for (auto& b : g_buttons) DrawButton(hdc, b);
}

void LayoutCustomers() {
    int x0 = 45, y0 = 170, cw = 168, ch = 118, gap = 12;
    for (size_t i = 0; i < sh.customers.size(); ++i) {
        int col = (int)i % 5, row = (int)i / 5;
        sh.customers[i].rc = { x0 + col * (cw + gap), y0 + row * (ch + gap),
                              x0 + col * (cw + gap) + cw, y0 + row * (ch + gap) + ch };
    }
}

void DrawShift(HDC hdc) {
    DrawHeader(hdc);
    int remain = (int)max(0.0, sh.duration - sh.elapsed);
    DrawTextAt(hdc, 30, 85, "营业中 · 剩余 " + to_string(remain) + " 秒", g_fontBig, RGB(111, 78, 55));
    DrawTextAt(hdc, 760, 88, "今日收入 " + money(sh.revenue + sh.tips), g_font, RGB(76, 138, 107));
    DrawBar(hdc, 30, 122, 920, 10, remain / sh.duration, RGB(201, 123, 74));

    DrawTextAt(hdc, 30, 145, "点击顾客卡片接单（虚线=已接单）", g_fontSmall, RGB(139, 117, 104));
    LayoutCustomers();
    for (auto& c : sh.customers) {
        RECT r = c.rc;
        COLORREF fill = c.queued ? RGB(245, 240, 232) : RGB(255, 255, 255);
        COLORREF line = c.queued ? RGB(200, 190, 180) : RGB(201, 123, 74);
        FillBox(hdc, r.left, r.top, r.right - r.left, r.bottom - r.top, fill, line);
        string dn = c.drink >= 0 ? DRINKS[c.drink].name : "菜单售罄";
        DrawTextAt(hdc, r.left + 10, r.top + 10, "顾客" + to_string(c.id), g_font, RGB(111, 78, 55));
        DrawTextAt(hdc, r.left + 10, r.top + 40, dn, g_font, RGB(62, 46, 37));
        if (c.drink >= 0)
            DrawTextAt(hdc, r.left + 10, r.top + 68, money(g.prices.at(DRINKS[c.drink].name)), g_fontSmall, RGB(201, 123, 74));
        DrawBar(hdc, r.left + 10, r.top + 92, r.right - r.left - 20, 8,
            c.patience / c.maxPatience,
            c.patience / c.maxPatience < .3 ? RGB(208, 96, 90) : RGB(76, 138, 107));
    }
    if (sh.customers.empty())
        DrawTextAt(hdc, 400, 300, "暂时没有顾客 ☕", g_font, RGB(139, 117, 104));

    FillBox(hdc, 30, 530, 760, 120, RGB(255, 253, 249), RGB(235, 220, 201));
    double progress = 0;
    string status = "咖啡师待命中";
    if (!sh.orders.empty()) {
        const Order& o = sh.orders.front();
        const Drink& d = DRINKS[o.drink];
        progress = o.progress / d.time;
        status = "正在制作: " + d.name;
    }
    DrawTextAt(hdc, 45, 545, status, g_font, RGB(111, 78, 55));
    DrawBar(hdc, 45, 580, 730, 12, progress, RGB(76, 138, 107));
    string q = "队列 " + to_string(sh.orders.size()) + " 单  |  已服务 " + to_string(sh.served) +
        " 杯  |  流失 " + to_string(sh.lost) + " 位";
    DrawTextAt(hdc, 45, 610, q, g_fontSmall, RGB(139, 117, 104));
    for (auto& b : g_buttons) DrawButton(hdc, b);
}

void DrawSettle(HDC hdc) {
    DrawTextAt(hdc, WND_W / 2 - 130, 90, "第 " + to_string(g.day) + " 天结算", g_fontBig, RGB(111, 78, 55));
    FillBox(hdc, 200, 150, 580, 380, RGB(255, 253, 249), RGB(235, 220, 201));
    int y = 175;
    auto row = [&](const string& n, double v, bool plus) {
        string s = n + "   " + (plus ? "+" : "-") + money(fabs(v));
        DrawTextAt(hdc, 230, y, s, g_font, plus ? RGB(76, 138, 107) : RGB(208, 96, 90));
        y += 40;
        };
    row("营业收入", st.revenue, true);
    row("顾客小费", st.tips, true);
    row("原料成本", st.ingredientCost, false);
    row("员工工资", st.salary, false);
    row("店铺租金", st.rent, false);
    if (st.eventCash) row("事件影响", st.eventCash, st.eventCash > 0);
    y += 10;
    DrawTextAt(hdc, 230, y, string("今日净利 ") + (st.profit >= 0 ? "+" : "-") + money(fabs(st.profit)),
        g_fontBig, RGB(111, 78, 55));
    y += 50;
    DrawTextAt(hdc, 230, y, "服务 " + to_string(st.served) + " 杯  |  流失 " + to_string(st.lost) +
        string(" 位  |  口碑 ") + (st.repDelta >= 0 ? "+" : "") + to_string((int)llround(st.repDelta * 10) / 10.0),
        g_fontSmall, RGB(139, 117, 104));
    y += 40;
    DrawTextAt(hdc, 230, y, "当前现金 " + money(g.cash) + "  |  口碑 " + to_string((int)llround(g.rep)),
        g_font, RGB(62, 46, 37));
    for (auto& b : g_buttons) DrawButton(hdc, b);
}

void DrawEnd(HDC hdc) {
    string title = g_bankrupt ? "资金链断裂！" : (g_success ? "恭喜通关！街角传奇咖啡馆！" : "30 天经营结束");
    DrawTextAt(hdc, WND_W / 2 - 220, 110, title, g_fontBig, RGB(111, 78, 55));
    string grade = g_score >= 20000 ? "S" : g_score >= 15000 ? "A" : g_score >= 10000 ? "B" :
        g_score >= 6000 ? "C" : "D";
    DrawTextAt(hdc, WND_W / 2 - 30, 190, "评级 " + grade, g_fontBig, RGB(201, 123, 74));
    DrawTextAt(hdc, WND_W / 2 - 170, 250, "综合评分 " + to_string(g_score), g_font, RGB(62, 46, 37));
    DrawTextAt(hdc, WND_W / 2 - 170, 300, "最终现金 " + money(g.cash), g_font, RGB(62, 46, 37));
    DrawTextAt(hdc, WND_W / 2 - 170, 350, "累计营收 " + money(g.totalRevenue), g_font, RGB(62, 46, 37));
    DrawTextAt(hdc, WND_W / 2 - 170, 400, "累计服务 " + to_string(g.served) + " 杯", g_font, RGB(62, 46, 37));
    for (auto& b : g_buttons) DrawButton(hdc, b);
}

// ============================ 逻辑 ============================

int readBest() {
    ifstream in("coffee_tycoon_best.txt");
    int v = 0;
    if (in) in >> v;
    return v;
}

void startShift() {
    sh = ShiftState();
    sh.total = estimateTraffic(g);
    SetScreen(SC_SHIFT);
    SetTimer(g_hwnd, 1, 100, nullptr);
}

void endShift() {
    KillTimer(g_hwnd, 1);
    double salary = g.staff * 70.0, rent = 60 + g.decor * 20.0;
    g.cash -= salary + rent;
    g.rep = clampv(g.rep + sh.repDelta, 0.0, 100.0);
    st = SettleInfo();
    st.revenue = sh.revenue; st.tips = sh.tips; st.ingredientCost = sh.ingredientCost;
    st.salary = salary; st.rent = rent; st.served = sh.served; st.lost = sh.lost; st.repDelta = sh.repDelta;
    for (auto& e : g.events) st.eventCash += e.cash;
    st.profit = sh.revenue + sh.tips - sh.ingredientCost - salary - rent;
    g.totalRevenue += sh.revenue + sh.tips;
    g.totalProfit += st.profit;
    SetScreen(SC_SETTLE);
}

void tick(double dt) {
    sh.elapsed += dt;
    if (sh.spawned < sh.total && sh.elapsed >= sh.nextSpawn) {
        int n = (max)(1, (int)ceil((double)sh.total / 18) + rndi(-1, 1));
        n = (min)(n, sh.total - sh.spawned);
        if (sh.elapsed > sh.duration - 4) n = (min)(n, 1);
        for (int i = 0; i < n; ++i) {
            Customer c;
            c.id = sh.nextId++;
            c.drink = pickDrink(g);
            c.maxPatience = 9 + g.decor * 1.5;
            c.patience = c.maxPatience;
            sh.customers.push_back(c);
            sh.spawned++;
        }
        sh.nextSpawn += (sh.duration - 2) / sh.total * rnd(.75, 1.25);
    }
    for (int i = (int)sh.customers.size() - 1; i >= 0; --i) {
        Customer& c = sh.customers[i];
        if (c.queued) continue;
        c.patience -= dt;
        if (c.patience <= 0) {
            sh.lost++; sh.repDelta -= 1.0; g.lost++;
            sh.customers.erase(sh.customers.begin() + i);
        }
    }
    if (sh.orders.empty() && !sh.customers.empty()) {
        // 队列由点击填充
    }
    double work = (1 + .3 * (g.staff - 1)) * speedMult(g);
    if (!sh.orders.empty()) {
        Order& o = sh.orders.front();
        const Drink& d = DRINKS[o.drink];
        o.progress += dt * work / d.time;
        if (o.progress >= 1) {
            double price = g.prices.at(d.name);
            double tip = (g.rep >= 70 && rnd(0, 1) < .25) ? ceil(rnd(1, 5)) : 0;
            g.cash += price + tip;
            sh.revenue += price; sh.tips += tip; sh.served++; sh.repDelta += .03; g.served++;
            sh.orders.erase(sh.orders.begin());
        }
    }
    if (sh.elapsed >= sh.duration) endShift();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

void handleClick(int mx, int my) {
    for (auto& b : g_buttons) {
        if (!b.enabled) continue;
        if (mx >= b.rc.left && mx <= b.rc.right && my >= b.rc.top && my <= b.rc.bottom) {
            int id = b.id;
            if (id == ID_START) { g = Game(); g.day = 1; prepareDay(g); SetScreen(SC_PREP); }
            else if (id == ID_OPEN) startShift();
            else if (id == ID_EARLY_CLOSE) endShift();
            else if (id == ID_RESTOCK) {
                int t = estimateTraffic(g);
                map<string, int> need = { {"beans", t}, {"milk", (int)llround(t * .65)}, {"sugar", (int)llround(t * .4)} };
                double cost = 0;
                for (auto& kv : need) cost += (max)(0, kv.second - g.inv.at(kv.first)) * ingPrice(g, kv.first);
                if (g.cash >= cost) {
                    for (auto& kv : need) g.inv[kv.first] = (max)(g.inv[kv.first], kv.second);
                    g.cash -= cost;
                }
                SetScreen(SC_PREP);
            }
            else if (id >= ID_BUY_BEANS && id <= ID_BUY_SUGAR) {
                string key = id == ID_BUY_BEANS ? "beans" : (id == ID_BUY_MILK ? "milk" : "sugar");
                double cost = ingPrice(g, key) * 5;
                if (g.cash >= cost) { g.cash -= cost; g.inv[key] += 5; }
                SetScreen(SC_PREP);
            }
            else if (id >= ID_PRICE_BASE && id < ID_PRICE_BASE + 10) {
                int k = (id - ID_PRICE_BASE) / 2;
                if (k >= 0 && k < (int)DRINKS.size() && unlocked(g, DRINKS[k])) {
                    double delta = (id % 2 == 0) ? -2 : 2;
                    g.prices[DRINKS[k].name] = clampv(g.prices[DRINKS[k].name] + delta, 2.0, 120.0);
                }
                SetScreen(SC_PREP);
            }
            else if (id == ID_HIRE) { if (g.cash >= 300 && g.staff < 4) { g.cash -= 300; g.staff++; } SetScreen(SC_PREP); }
            else if (id == ID_FIRE) { if (g.staff > 1) g.staff--; SetScreen(SC_PREP); }
            else if (id == ID_DECOR) {
                double c = decorCost(g);
                if (g.decor < 5 && g.cash >= c) { g.cash -= c; g.decor++; }
                SetScreen(SC_PREP);
            }
            else if (id == ID_NEXT) {
                g_bankrupt = g.cash < 0;
                if (g_bankrupt || g.day >= 30) {
                    g_score = (int)llround(g.cash + g.rep * 40 + g.decor * 500 + g.staff * 300);
                    g_success = !g_bankrupt && g.cash >= 8000 && g.rep >= 75;
                    int best = readBest();
                    if (g_score > best) { ofstream out("coffee_tycoon_best.txt"); out << g_score; }
                    SetScreen(SC_END);
                }
                else {
                    g.day++;
                    prepareDay(g);
                    SetScreen(SC_PREP);
                }
            }
            else if (id == ID_RESTART) { g = Game(); g.day = 1; prepareDay(g); SetScreen(SC_PREP); }
            return;
        }
    }
    if (g_screen == SC_SHIFT) {
        LayoutCustomers();
        for (auto& c : sh.customers) {
            RECT r = c.rc;
            if (c.queued || c.drink < 0) continue;
            if (mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom) {
                const Drink& d = DRINKS[c.drink];
                if (hasIngredients(g, d) && (int)sh.orders.size() < g.staff + 2) {
                    Order o;
                    o.drink = c.drink; o.custId = c.id; o.cost = d.cost; o.costVal = costValue(g, d);
                    for (auto& kv : o.cost) g.inv[kv.first] -= kv.second;
                    sh.ingredientCost += o.costVal;
                    sh.orders.push_back(o);
                    c.queued = true;
                }
                return;
            }
        }
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        LOGFONTW lf = {};
        lf.lfHeight = -20; lf.lfWeight = FW_NORMAL;
        wcscpy_s(lf.lfFaceName, L"Microsoft YaHei");
        g_font = CreateFontIndirectW(&lf);
        lf.lfHeight = -30; lf.lfWeight = FW_BOLD;
        g_fontBig = CreateFontIndirectW(&lf);
        lf.lfHeight = -16; lf.lfWeight = FW_NORMAL;
        g_fontSmall = CreateFontIndirectW(&lf);
        SetScreen(SC_START);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH br = CreateSolidBrush(RGB(255, 247, 236));
        FillRect(hdc, &rc, br);
        DeleteObject(br);
        switch (g_screen) {
        case SC_START: DrawStart(hdc); break;
        case SC_PREP: DrawPrep(hdc); break;
        case SC_SHIFT: DrawShift(hdc); break;
        case SC_SETTLE: DrawSettle(hdc); break;
        case SC_END: DrawEnd(hdc); break;
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_TIMER:
        if (wp == 1 && g_screen == SC_SHIFT) tick(0.1);
        return 0;
    case WM_LBUTTONDOWN:
        handleClick((int)LOWORD(lp), (int)HIWORD(lp));
        return 0;
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        if (g_fontBig) DeleteObject(g_fontBig);
        if (g_fontSmall) DeleteObject(g_fontSmall);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static int runApp(HINSTANCE hInst, int nCmdShow) {
    SetProcessDPIAware(); // 避免系统缩放导致窗口和字体被放大
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"CoffeeTycoonWin32";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    if (!RegisterClassW(&wc)) return 1;
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"豆香小馆 · 咖啡店经营", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, WND_W, WND_H + 30,
        nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

// Windows 窗口项目（/SUBSYSTEM:WINDOWS）使用这个入口
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    return runApp(hInst, nCmdShow);
}

// 控制台项目（/SUBSYSTEM:CONSOLE）使用这个入口：先隐藏黑色控制台窗口，再打开游戏窗口
int main() {
    HWND con = GetConsoleWindow();
    if (con) ShowWindow(con, SW_HIDE);
    return runApp(GetModuleHandleW(nullptr), SW_SHOW);
}
