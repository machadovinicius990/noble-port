// G15.8b (build/g158b.exe, -DG158B on top of -DG158): TROOPS page of the scene picker and its list of units. Included by g156_picker.inc.
// It only edits the two lists kept in memory; START writes them to trailer_battle.ini (g156_write) and the G15.8a code reads them from there.
// Every change is tried with the same check_side() that reads the file: refused = nothing changes and the reason is shown.
enum { P_SCENE, P_TROOPS, P_LIST };
typedef std::vector<std::pair<int, int>> TList;                          // index of kTroops, squads
int g158b_count(); void g158b_unit(int i, std::string* label, int* cls); int g158b_limit(int cls);   // cls -1: squads of a side
std::string g158b_check(const TList& l, int map_sel);
void g158b_side(int side, int map_sel, TList* l, std::string* err);
void g158b_out(int side, const TList& l);
static const char* const kTSide[2] = {"ALLIES", "ENEMIES"};
static const char* const kTCls[3] = {"INFANTRY", "ARTILLERY", "VEHICLES"};
static TList g_tl[2]; static bool g_trnd[2] = {true, true}; static std::string g_tnote[2], g_tmsg, g_tfile;
enum { A_RANDOM, A_CHOOSE, A_UNIT, A_MINUS, A_PLUS, A_DEL, A_ADD, A_PICK };
struct TItem { void* b; int page, act, side, arg; float x, y, w, h; bool on; };   // side: column (TROOPS) or class (LIST)
static std::vector<TItem> g_ti; static int g_tf[3] = {-1, -1, -1}, g_tside = 0;
static void *g_tqty[2][5], *g_tcount[2], *g_tcls[2], *g_tempty[2], *g_tmsgl, *g_tscene, *g_ltitle, *g_lcount, *g_lmsg, *g_pback, *g_pstartb, *g_ptroopb;
static float g_pFX = 0, g_pFY = 0, g_pSH = 0;
static float tX(float x) { return g_pFX + x * g_puk; }
static float tY(float top, float h) { return g_pSH - g_pFY - (top + h) * g_puk; }
static void t_text(void* lb, const std::string& s, float x, float top, float sc, int color, int align, float maxw) {   // x: left edge or centre
    if (!valid_obj(lb)) return;
    NdkStr n = make_ndk_str(s); f_settext(lb, &n); recolor(lb, color); sc *= g_puk;
    float tw = s.empty() ? 0.f : f_textwidth(lb, false); if (tw * sc > maxw * g_puk) sc = maxw * g_puk / tw;
    f_scale(lb, sc, sc, 1.f); pmove(lb, tX(x) - (align ? tw * sc * 0.5f : 0.f), tY(top, 10), 0.f);
}
static void t_button(void* b, const std::string& s, float w, float h, int tint, int ink, float sc) {
    NdkStr n = make_ndk_str(s); f_setlabel(b, &n);
    void* lb = nullptr; sc *= g_puk;
    if (rd((uint8_t*)b + 0x930, &lb, 8) && valid_obj(lb)) { f_scale(lb, 1.f, 1.f, 1.f); const float tw = f_textwidth(lb, false), mx = (w - 6.f) * g_puk; if (tw * sc > mx) sc = mx / tw; }
    key_look(b, w * g_puk, h * g_puk, tint, ink, sc);
}
static int t_squads(int s, int cls) { int n = 0, c; std::string l; for (auto& q : g_tl[s]) { g158b_unit(q.first, &l, &c); if (cls < 0 || c == cls) n += q.second; } return n; }
static int t_has(int s, int u) { for (auto& q : g_tl[s]) if (q.first == u) return q.second; return 0; }
static std::string t_side_err(int s) { return g_trnd[s] ? "" : g158b_check(g_tl[s], g_psel[0]); }   // an accepted list can stop fitting when the map changes
static std::string t_notes() {
    std::string r;
    for (int s = 0; s < 2; ++s) { const std::string e = t_side_err(s), n = !e.empty() ? e : g_tnote[s]; if (!n.empty()) r += (r.empty() ? "" : "   ") + std::string(kTSide[s]) + ": " + n; }
    return r;
}
static TList t_with(int s, int u, int d) {
    TList l = g_tl[s]; bool seen = false;
    for (size_t i = 0; i < l.size(); ++i) if (l[i].first == u) { seen = true; l[i].second += d; if (l[i].second <= 0) l.erase(l.begin() + i); break; }
    if (!seen && d > 0) l.push_back({u, d});
    return l;
}
// empty string: allowed. A list that already has a problem (map changed) can still be edited towards a good one
static std::string t_refusal(int s, const TList& l) {
    if (l.empty()) return "";
    const std::string e = g158b_check(l, g_psel[0]); if (e.empty()) return e;
    return !g_trnd[s] && e == t_side_err(s) ? "" : e;
}
static void t_cell(TItem& t) {
    if (!valid_obj(t.b)) return;
    pshow(t.b, t.on); if (!t.on) return;
    const bool fo = g_tf[t.page] >= 0 && &g_ti[g_tf[t.page]] == &t; const int s = t.page == P_LIST ? g_tside : t.side;
    std::string l; int c = 0; bool sel = false, dim = false; float sc = 0.80f;
    switch (t.act) {
        case A_RANDOM: l = "RANDOM"; sel = g_trnd[s]; break;
        case A_CHOOSE: l = "CHOOSE"; sel = !g_trnd[s]; break;
        case A_UNIT: g158b_unit(g_tl[s][t.arg].first, &l, &c); break;
        case A_MINUS: l = "-"; break;
        case A_PLUS: l = "+"; dim = !t_refusal(s, t_with(s, g_tl[s][t.arg].first, 1)).empty(); break;
        case A_DEL: l = "X"; break;
        case A_ADD: l = "+ ADD A UNIT"; break;
        case A_PICK: { g158b_unit(t.arg, &l, &c); const int n = t_has(s, t.arg); if (n) { l += "  X" + std::to_string(n); sel = true; } dim = !t_refusal(s, t_with(s, t.arg, 1)).empty(); sc = 0.66f; break; }
    }
    if (fo) l = t.w < 30 ? "[" + l + "]" : "> " + l + " <";
    t_button(t.b, l, t.w, t.h, sel ? 0x8A6A2E : fo ? 0xFFE6A8 : 0xFFFFFF, sel ? (dim ? 0xC9B98F : 0xFFF6DC) : dim ? 0x9A8B74 : kInk, sc);
}
static std::string t_classes(int s) { std::string r; for (int c = 0; c < 3; ++c) r += std::string(c ? "    " : "") + kTCls[c] + " " + std::to_string(t_squads(s, c)) + "/" + std::to_string(g158b_limit(c)); return r; }
static bool pick_troops() {   // lines of the SCENE page; true: START must wait, a list does not fit the scene
    std::string i = "TROOPS:";
    for (int s = 0; s < 2; ++s) { const int n = t_squads(s, -1); i += std::string(s ? ",  " : "  ") + kTSide[s] + (g_trnd[s] ? " RANDOM" : " " + std::to_string(n) + (n == 1 ? " SQUAD" : " SQUADS")); }
    const int keep = g_pgb; g_pgb = P_SCENE;
    t_text(g_ptroop, i, 284.5f, 236.5f, 0.66f, kInk2, 1, 505); const std::string n = t_notes();
    t_text(g_pwarn, !g_tmsg.empty() ? g_tmsg : g_tfile + (g_tfile.empty() || n.empty() ? "" : "   ") + n, 284.5f, 248.f, 0.70f, kConflictInk, 1, 505); g_pgb = keep;
    return !t_side_err(0).empty() || !t_side_err(1).empty();
}
static void t_refresh() {
    if (g_page == P_SCENE) { pick_troops(); return; }
    const std::string msg = !g_tmsg.empty() ? g_tmsg : t_notes();
    if (g_page == P_LIST) {
        t_text(g_ltitle, std::string(kTSide[g_tside]) + ": ADD UNITS", 284.5f, 17.f, 1.35f, kParch, 1, 400);
        t_text(g_lcount, std::to_string(t_squads(g_tside, -1)) + "/" + std::to_string(g158b_limit(-1)) + " SQUADS    " + t_classes(g_tside), 325.f, 291.f, 0.86f, kParch, 1, 370);
        t_text(g_lmsg, msg, 284.5f, 244.f, 0.84f, kConflictInk, 1, 505);
    } else {
        for (int s = 0; s < 2; ++s) {
            const float x = s ? 294.f : 34.f; const int rows = g_trnd[s] ? 0 : (int)g_tl[s].size();
            for (TItem& t : g_ti) if (t.page == P_TROOPS && t.side == s) {
                if (t.act >= A_UNIT && t.act <= A_DEL) t.on = t.arg < rows;
                if (t.act == A_ADD) { t.on = rows < 5; t.y = 63.f + 24.f * rows; pmove(t.b, tX(t.x), tY(t.y, t.h), 0.f); }
            }
            for (int r = 0; r < 5; ++r) t_text(g_tqty[s][r], r < rows ? std::to_string(g_tl[s][r].second) : "", x + 168, 68 + 24.f * r, 1.05f, kInk, 1, 24);
            t_text(g_tempty[s], g_trnd[s] ? "THE GAME DRAWS THIS SIDE" : "", x + 119.5f, 96, 0.80f, kInk2, 1, 230);
            t_text(g_tcount[s], g_trnd[s] ? "" : std::to_string(t_squads(s, -1)) + " / " + std::to_string(g158b_limit(-1)) + " SQUADS", x, 187, 0.95f, kInk, 0, 239);
            t_text(g_tcls[s], g_trnd[s] ? "" : t_classes(s), x, 201, 0.74f, kInk2, 0, 239);
        }
        t_text(g_tmsgl, msg, 284.5f, 222, 0.88f, kConflictInk, 1, 505);
        std::string sc = "SCENE: "; for (int g = 0; g < 4; ++g) { const PickOpt& o = kPick[g].opts[g_psel[g]]; sc += (g ? ", " : "") + std::string(o.sum ? o.sum : o.label); }
        t_text(g_tscene, sc, 284.5f, 240, 0.78f, kInk2, 1, 505);
        if (g_tf[P_TROOPS] >= 0 && !g_ti[g_tf[P_TROOPS]].on) {   // the focused row is gone: its column's ADD button
            const int s = g_ti[g_tf[P_TROOPS]].side; for (size_t i = 0; i < g_ti.size(); ++i) if (g_ti[i].page == P_TROOPS && g_ti[i].side == s && g_ti[i].act == A_ADD && g_ti[i].on) g_tf[P_TROOPS] = (int)i;
        }
    }
    for (TItem& t : g_ti) if (t.page == g_page) t_cell(t);
}
static void t_troops_button(bool fo) { if (g_ptroopb) t_button(g_ptroopb, fo ? "> TROOPS <" : "TROOPS", 84, 20, fo ? 0xFFE6A8 : kBrass, kInk, 0.86f); }
static void t_go(int page) {
    g_tmsg.clear();
    pg_go(page); pshow(g_pstartb, page != P_LIST);
    t_button(g_pback, page == P_SCENE ? "BACK" : page == P_TROOPS ? "< SCENE" : "DONE", 76, 20, kBrass, kInk, 0.86f);
    t_refresh(); slog("G15.8b page: %s%s", page == P_SCENE ? "SCENE" : page == P_TROOPS ? "TROOPS" : "UNITS for ", page == P_LIST ? kTSide[g_tside] : "");
}
static void t_log(int s, const char* what) {
    std::string r, l; int c; for (auto& q : g_tl[s]) { g158b_unit(q.first, &l, &c); r += " " + l + ":" + std::to_string(q.second); }
    slog("G15.8b %s: %s ->%s%s", kTSide[s], what, g_trnd[s] ? " RANDOM" : "", g_trnd[s] ? "" : r.c_str());
}
static void t_set(int s, const TList& l, const char* what) {
    const std::string e = t_refusal(s, l);
    if (!e.empty()) { g_tmsg = std::string(kTSide[s]) + ": " + e; slog("G15.8b %s: %s refused: %s", kTSide[s], what, e.c_str()); return; }
    g_tl[s] = l; g_trnd[s] = l.empty(); g_tnote[s].clear(); g_tmsg.clear(); t_log(s, what);
}
static void t_open_list(int s) { if (g_trnd[s]) g_tl[s].clear(); g_tside = s; g_tf[P_LIST] = -1; t_go(P_LIST); }
static void t_do(const TItem t) {
    const int s = t.page == P_LIST ? g_tside : t.side; const int u = t.act >= A_UNIT && t.act <= A_DEL && t.arg < (int)g_tl[s].size() ? g_tl[s][t.arg].first : t.arg;
    switch (t.act) {
        case A_RANDOM: g_trnd[s] = true; g_tnote[s].clear(); g_tmsg.clear(); t_log(s, "RANDOM"); break;
        case A_CHOOSE: if (g_tl[s].empty()) { t_open_list(s); return; } g_trnd[s] = false; g_tnote[s].clear(); g_tmsg.clear(); t_log(s, "CHOOSE"); break;
        case A_UNIT: case A_ADD: t_open_list(s); return;
        case A_MINUS: t_set(s, t_with(s, u, -1), "-1 squad"); break;
        case A_PLUS: case A_PICK: t_set(s, t_with(s, u, 1), "+1 squad"); break;
        case A_DEL: t_set(s, t_with(s, u, -99), "unit removed"); break;
    }
    t_refresh();
}
static void t_focus(int i) {
    const int o = g_tf[g_page]; g_tf[g_page] = i; if (o >= 0) t_cell(g_ti[o]); if (i >= 0) t_cell(g_ti[i]);
}
static int t_first(int page, int side) { for (size_t i = 0; i < g_ti.size(); ++i) if (g_ti[i].page == page && g_ti[i].side == side && g_ti[i].on) return (int)i; return -1; }
static void t_arrow(int vk) {
    const int f = g_tf[g_page]; if (f < 0) { t_focus(t_first(g_page, 0)); return; }
    const TItem& a = g_ti[f]; const bool hor = vk == VK_LEFT || vk == VK_RIGHT; const float cx = a.x + a.w * 0.5f, cy = a.y + a.h * 0.5f;
    int bi = -1; float best = 1e9f;
    for (size_t i = 0; i < g_ti.size(); ++i) {
        const TItem& t = g_ti[i]; if (t.page != g_page || !t.on || (int)i == f) continue;
        const float gap = vk == VK_RIGHT ? t.x - (a.x + a.w) : vk == VK_LEFT ? a.x - (t.x + t.w) : vk == VK_DOWN ? t.y - (a.y + a.h) : a.y - (t.y + t.h);
        if (gap < -0.5f || (!hor && g_page == P_TROOPS && t.side != a.side)) continue;      // up and down stay in the column
        float side = hor ? fabsf(t.y + t.h * 0.5f - cy) : fabsf(t.x + t.w * 0.5f - cx);
        if (!hor && t.x < cx && t.x + t.w > cx) side = 0;
        const float cost = hor ? gap + side * 3.f : gap * 3.f + side;                        // sideways: same row first; up and down: next row first
        if (cost < best) { best = cost; bi = (int)i; }
    }
    if (bi >= 0) t_focus(bi);
}
static void t_start() {
    g_tmsg = "CANNOT START.";
    for (int s = 0; s < 2; ++s) if (const std::string e = t_side_err(s); !e.empty()) g_tmsg += "  " + std::string(kTSide[s]) + ": " + e;
    if (pick_troops()) { t_refresh(); slog("G15.8b START refused: %s", g_tmsg.c_str()); return; }
    g_tmsg.clear();
    for (int s = 0; s < 2; ++s) { TList none; g158b_out(s, g_trnd[s] ? none : g_tl[s]); t_log(s, "START"); }
    pick_start_write();
}
// true: the key or click was used here; false: it belongs to the SCENE page
static bool t_key(int k) {
    if (k == VK_RETURN && g_page != P_LIST) { t_start(); return true; }
    if (g_page == P_SCENE) {
        if (k == 3000) { t_go(P_TROOPS); return true; }
        if (k >= 1000) g_tmsg.clear();
        if (k >= 1000 || k == VK_ESCAPE) return false;
        // the TROOPS button is the fifth stop of Tab, below the two columns
        if (g_pfg == 4 && g_pfocus) {
            if (k == VK_SPACE) { t_go(P_TROOPS); return true; }
            if (k == VK_DOWN) return true;
            g_pfg = 0; g_pfi = g_psel[0]; t_troops_button(false);
            if (k == VK_TAB) pick_focus(0, g_psel[0]); else if (k == -VK_TAB || k == VK_RIGHT) pick_focus(3, g_psel[3]); else pick_focus(0, 12);
            return true;
        }
        const bool tab = g_pfocus && ((k == VK_TAB && g_pfg == 3) || (k == -VK_TAB && g_pfg == 0));
        const int g = g_pfg, i = g_pfi; if (!tab && (k != VK_DOWN || !g_pfocus)) return false;
        if (!tab) { pick_arrow(k); if (g != g_pfg || i != g_pfi) return true; }                // nothing below: the button
        g_pfg = 4; g_pfi = 0; pick_cell(g, i); t_troops_button(true); slog("G15.8b focus TROOPS button"); return true;
    }
    if (k >= 5000) { const int i = k - 5000; if (i < (int)g_ti.size() && g_ti[i].page == g_page && g_ti[i].on) t_do(g_ti[i]); return true; }
    if (k >= 1000) return true;
    const int f = g_tf[g_page];
    if (k == VK_ESCAPE || k == VK_RETURN) t_go(g_page - 1);
    else if (k == VK_SPACE) { if (f >= 0) t_do(g_ti[f]); else t_focus(t_first(g_page, 0)); }
    else if (k == VK_TAB || k == -VK_TAB) { const int n = g_page == P_LIST ? 3 : 2; t_focus(t_first(g_page, f < 0 ? 0 : (g_ti[f].side + (k > 0 ? 1 : n - 1)) % n)); }
    else t_arrow(k);
    return true;
}
static void t_build(void* w, void* L) {
    auto add = [&](void* o) { vfn<void (SYSV*)(void*, void*)>(w, 0x598)(w, o); };
    auto lab = [&]() { void* o = make_label(L, ""); if (o) { add(o); pmove(o, tX(0), tY(0, 10), 0.f); } return o; };   // placed at once: the page of a label is the one being built
    auto fix = [&](const char* s, float x, float top, float sc, int color, int align) { t_text(lab(), s, x, top, sc, color, align, 540); };
    auto rule = [&](float x, float top, float ww) { pmove(fill_rect(w, tX(x), tY(top, 0.4f), ww * g_puk, 0.8f, kInkRule, 1.f), tX(x), tY(top, 0.4f), 0.f); };
    auto item = [&](int page, int act, int side, int arg, float x, float y, float ww, float h) {
        void* b = make_button(L, " "); if (!b) return;
        char nm[24]; snprintf(nm, sizeof nm, "scene:t:%d", (int)g_ti.size()); set_name(b, nm);
        g_ti.push_back({b, page, act, side, arg, x, y, ww, h, true}); t_button(b, " ", ww, h, 0xFFFFFF, kInk, 0.8f); pmove(b, tX(x), tY(y, h), 0.f); add(b);
    };
    g_ti.clear(); g_ti.reserve(128); g_tf[0] = g_tf[1] = g_tf[2] = -1; g_tmsg.clear();
    g_pgb = P_TROOPS; fix("SKIRMISH TROOPS", 284.5f, 17.f, 1.35f, kParch, 1);
    for (int s = 0; s < 2; ++s) {
        const float x = s ? 294.f : 34.f;
        fix(kTSide[s], x, 41, 1.05f, s ? 0x8E2420 : 0x1F4E8C, 0); rule(x, 57, 239);
        item(P_TROOPS, A_RANDOM, s, 0, x + 117, 37, 58, 16); item(P_TROOPS, A_CHOOSE, s, 0, x + 181, 37, 58, 16);
        for (int r = 0; r < 5; ++r) {
            const float y = 63.f + 24.f * r;
            item(P_TROOPS, A_UNIT, s, r, x, y, 128, 20); item(P_TROOPS, A_MINUS, s, r, x + 134, y, 20, 20); item(P_TROOPS, A_PLUS, s, r, x + 182, y, 20, 20); item(P_TROOPS, A_DEL, s, r, x + 219, y, 20, 20);
            g_tqty[s][r] = lab();
        }
        item(P_TROOPS, A_ADD, s, 0, x, 63, 128, 20); g_tempty[s] = lab(); g_tcount[s] = lab(); g_tcls[s] = lab();
    }
    g_tmsgl = lab(); g_tscene = lab();
    const char* h1[4] = {"ARROWS: MOVE    TAB: SIDE", "SPACE: CHOOSE", "ENTER: START", "ESC: SCENE"};
    for (int i = 0; i < 4; ++i) fix(h1[i], 88.f + 131.f * i, 265, 0.78f, 0xC8BAA0, 1);
    g_pgb = P_LIST; g_ltitle = lab(); g_lcount = lab(); g_lmsg = lab();
    float y = 35; int cls = -1, n = 0; std::string l;
    for (int i = 0, c; i < g158b_count(); ++i) {
        g158b_unit(i, &l, &c);
        if (c != cls) { if (cls >= 0) y += ((n + 5) / 6) * 18.5f; cls = c; n = 0; fix(kTCls[c], 34, y, 0.80f, 0x7A4B10, 0); y += 11.5f; }
        item(P_LIST, A_PICK, c, i, 34.f + (n % 6) * 84.f, y + (n / 6) * 18.5f, 80, 15.5f); ++n;
    }
    const char* h2[3] = {"ARROWS: MOVE    TAB: CLASS", "SPACE: ADD 1 SQUAD", "ENTER, ESC: DONE"};
    for (int i = 0; i < 3; ++i) fix(h2[i], 110.f + 174.f * i, 265, 0.78f, 0xC8BAA0, 1);
    g_pgb = P_SCENE;
    if ((g_ptroopb = make_button(L, "TROOPS"))) { set_name(g_ptroopb, "scene:troops"); t_troops_button(false); pmove(g_ptroopb, tX(242.5f), tY(286, 20), 0.f); add(g_ptroopb); }
    g_pgb = -1;
}
