// G15.8a (build/g158a.exe, -DG158 on top of -DG156A): troops of each side from trailer_battle.ini. Included by g152_trailer.cpp.
//   aliados  = infantaria:2, elefante:1        inimigos = RANDOM        (allies / enemies also accepted; no key = RANDOM = the game's draw)
// A list is checked as a whole: any mistake gives that side back to the game's draw, with the reason on the scene picker and in the log.
// It is applied once, after the outermost Game::setUpSkirmishBattle (the function calls itself when the drawn difficulty does not fit):
// the chosen squads join the army the game drew (Squad::Squad + Player::addSquad, the calls the game itself makes), then the drawn
// squads leave (Player::removeSquad). Heroes, enemy armour and officers are not touched.
enum { INF, ART, VEH };
enum { LAND, AIR, BOAT };
struct Troop { int id; const char *pt, *en; int cls, kind; };
static const Troop kTroops[] = {
    {1003, "prisioneiro", "prisoner", INF, LAND}, {1004, "milicia", "militia", INF, LAND}, {1005, "infantaria", "infantry", INF, LAND},
    {1006, "tropa_de_choque", "shock_trooper", INF, LAND}, {1007, "elite", "elite_infantry", INF, LAND}, {1008, "elite_superior", "upper_elite", INF, LAND},
    {1009, "dragao", "dragoon", INF, LAND}, {1010, "cavaleiro_rifle", "rifle_knight", INF, LAND}, {1011, "cavaleiro_sabre", "saber_knight", INF, LAND},
    {1012, "paladino", "paladin", INF, LAND}, {1013, "atirador", "sharpshooter", INF, LAND}, {1014, "caca_tanque", "tank_buster", INF, LAND},
    {1015, "fura_blindagem", "armor_buster", INF, LAND}, {1016, "pioneiro", "pioneer", INF, LAND}, {1017, "engenheiro", "engineer", INF, LAND},
    {1019, "vampiro", "vampire", INF, LAND}, {1020, "ghoul", "ghoul", INF, LAND}, {1021, "cavalaria", "cavalry", INF, LAND},
    {1023, "cavalaria_de_assalto", "assault_cavalry", INF, LAND}, {1040, "porta_bandeira", "flag_bearer", INF, LAND}, {1041, "sargento", "sergeant", INF, LAND},
    {1042, "elite_2", "elite_2", INF, LAND}, {1054, "sargento_2", "sergeant_2", INF, LAND}, {1056, "tesla_saltador", "tesla_jumper", INF, LAND},
    {1057, "tesla_pesado", "tesla_heavy_gunner", INF, LAND}, {1062, "javelin", "javelin", INF, LAND}, {1063, "tesla_protetor", "tesla_protector", INF, LAND},
    {1066, "infantaria_escudo", "shield_infantry", INF, LAND},
    {1024, "agar", "agar_gun", ART, LAND}, {1025, "antiaereo", "aa_flak_gun", ART, LAND}, {1026, "gatling", "gatling_gun", ART, LAND},
    {1027, "gardner", "gardner_gun", ART, LAND}, {1028, "williams", "williams_gun", ART, LAND}, {1029, "parrott", "parrott_cannon", ART, LAND},
    {1030, "whitworth", "whitworth_cannon", ART, LAND}, {1031, "morteiro", "mortar", ART, LAND}, {1036, "anti_dirigivel", "anti_airship_cannon", ART, LAND},
    {1052, "bacamarte", "blunderbuss", ART, LAND},
    {1032, "landship_mk2", "mkii_landship", VEH, LAND}, {1033, "carruagem_a_vapor", "steam_carriage", VEH, LAND}, {1053, "landship", "landship_tank", VEH, LAND},
    {1055, "elefante", "war_elephant", VEH, LAND}, {1065, "georgeson", "georgeson_tank", VEH, LAND}, {1060, "balao", "war_balloon", VEH, LAND},
    {1061, "aviao", "wright_plane", VEH, LAND},
    {1034, "dirigivel", "airship", VEH, AIR}, {1035, "fragata", "frigate", VEH, AIR},
    {1037, "barco_batedor", "scout_ship", VEH, BOAT}, {1038, "brigue", "brig", VEH, BOAT}, {1039, "encouracado", "ironclad_ship", VEH, BOAT}};
static const int kMaxSide = 5, kMaxCls[3] = {4, 3, 3};
struct Side { std::string raw; std::vector<std::pair<const Troop*, int>> list; std::string err; bool chosen() const { return !list.empty() && err.empty(); } };
static Side g_side[2];   // 0 allies, 1 enemies: raw text of the file, filled by read_file()
static const char* const kSideName[2] = {"ALLIES", "ENEMIES"};
static const char* const kClsName[3] = {"INFANTRY", "ARTILLERY", "VEHICLES"};

static int troop_key(const std::string& k) { return k == "aliados" || k == "allies" ? 0 : k == "inimigos" || k == "enemies" ? 1 : -1; }
static std::string upper(std::string s) { for (char& c : s) c = (char)toupper((unsigned char)c); return s; }
static bool digits(const std::string& s) { return !s.empty() && s.size() < 6 && s.find_first_not_of("0123456789") == std::string::npos; }
// map: the value of `mapa` (map id, or < 0 when it is drawn)
static void check_side(Side& s, int map) {
    s.list.clear(); s.err.clear();
    if (s.raw == "random") return;
    if (s.raw.empty()) { s.err = "EMPTY LIST"; return; }
    int total = 0, cls[3] = {}, support = 0; bool boat = false;
    for (size_t p = 0; p <= s.raw.size();) {
        size_t e = s.raw.find(',', p); if (e == std::string::npos) e = s.raw.size();
        const std::string item = trim(s.raw.substr(p, e - p)); p = e + 1;
        const size_t c = item.find(':');
        std::string name = trim(item.substr(0, c)); const std::string num = c == std::string::npos ? "1" : trim(item.substr(c + 1));
        for (char& ch : name) if (ch == ' ') ch = '_';
        if (name.empty()) { s.err = "EMPTY ITEM IN THE LIST"; break; }
        if (name == "random") { s.err = "RANDOM CANNOT BE MIXED WITH UNITS"; break; }
        const Troop* t = nullptr;
        for (const Troop& k : kTroops) if (name == k.pt || name == k.en || (digits(name) && atoi(name.c_str()) == k.id)) t = &k;
        if (!t) {
            const int id = digits(name) ? atoi(name.c_str()) : 0;
            s.err = id >= 1000 && id <= 1066 ? "'" + name + "' IS NOT A TROOP (HERO, BUILDING OR EMPTY TYPE)" : "UNKNOWN UNIT '" + upper(name.substr(0, 24)) + "'"; break;
        }
        const int n = digits(num) ? atoi(num.c_str()) : 0;
        if (n < 1) { s.err = "BAD QUANTITY '" + upper(num.substr(0, 10)) + "' FOR " + upper(t->en); break; }
        total += n; cls[t->cls] += n; if (t->kind != LAND) support += n;
        if (t->kind == BOAT) boat = true;
        bool seen = false; for (auto& q : s.list) if (q.first == t) { q.second += n; seen = true; }
        if (!seen) s.list.push_back({t, n});
    }
    if (s.err.empty() && total > kMaxSide) s.err = std::to_string(total) + " SQUADS, THE LIMIT IS " + std::to_string(kMaxSide);
    for (int i = 0; i < 3 && s.err.empty(); ++i) if (cls[i] > kMaxCls[i]) s.err = std::to_string(cls[i]) + " " + kClsName[i] + ", THE LIMIT IS " + std::to_string(kMaxCls[i]);
    if (s.err.empty() && support == total) s.err = "AIRSHIPS AND SHIPS NEED A GROUND SQUAD WITH THEM";
    if (s.err.empty() && support > 1) s.err = "ONLY 1 AIRSHIP OR SHIP, AS IN THE GAME'S DRAW";
    if (s.err.empty() && boat && map != 8005 && map != 8006 && map != 8008) s.err = "SHIPS NEED THE MAP HARBOR, BEACH OR BEACH TOWN";
    if (!s.err.empty()) s.list.clear();
}
static void check_sides(int map, bool log) {
    for (int i = 0; i < 2; ++i) {
        check_side(g_side[i], map); if (!log) continue;
        if (!g_side[i].err.empty()) slog("G15.8a ERROR: %s list '%s': %s -> this side is drawn by the game", kSideName[i], g_side[i].raw.c_str(), g_side[i].err.c_str());
    }
}
// scene picker: reads the file again and checks it against the map shown there (index of the picker; the last one is RANDOM)
void g158_status(int map_sel, std::string* info, std::string* warn) {
    read_file(); check_sides(map_sel < kCount[K_MAP] ? id_of(K_MAP, kWrite[K_MAP][map_sel]) : -1, true);
    *info = "TROOPS:"; warn->clear();
    for (int i = 0; i < 2; ++i) {
        int n = 0; for (auto& q : g_side[i].list) n += q.second;
        *info += std::string(i ? ",  " : "  ") + kSideName[i] + (g_side[i].chosen() ? " " + std::to_string(n) + (n == 1 ? " SQUAD FROM THE FILE" : " SQUADS FROM THE FILE") : " RANDOM");
        if (!g_side[i].err.empty()) *warn += (warn->empty() ? "" : "   ") + std::string(kSideName[i]) + ": " + g_side[i].err + ".";
    }
    if (!warn->empty()) *warn += " RANDOM USED";
}

#ifdef G158B
// TROOPS page (g158b_page.inc, other source file): units by their index in kTroops; the page never decides a rule by itself
typedef std::vector<std::pair<int, int>> TList;
static const int kTroopN = (int)(sizeof kTroops / sizeof kTroops[0]);
static int map_of(int map_sel) { return map_sel < kCount[K_MAP] ? id_of(K_MAP, kWrite[K_MAP][map_sel]) : -1; }
int g158b_count() { return kTroopN; }
int g158b_limit(int cls) { return cls < 0 ? kMaxSide : kMaxCls[cls]; }
void g158b_unit(int i, std::string* label, int* cls) { *label = upper(kTroops[i].en); for (char& c : *label) if (c == '_') c = ' '; *cls = kTroops[i].cls; }
static std::string list_text(const TList& l) { std::string r; for (auto& q : l) r += (r.empty() ? "" : ", ") + std::string(kTroops[q.first].pt) + (q.second > 1 ? ":" + std::to_string(q.second) : ""); return r; }
std::string g158b_check(const TList& l, int map_sel) { Side s; s.raw = list_text(l); check_side(s, map_of(map_sel)); return s.err; }
void g158b_side(int side, int map_sel, TList* l, std::string* err) {   // as read by the last read_file()
    Side s = g_side[side]; check_side(s, map_of(map_sel)); l->clear(); *err = s.err;
    for (auto& q : s.list) l->push_back({(int)(q.first - kTroops), q.second});
}
void g158b_out(int side, const TList& l) { g_tout[side] = l.empty() ? "RANDOM" : list_text(l); }
#endif

typedef void (SYSV* PFN_squad)(void*, int, int);
typedef void (SYSV* PFN_addsq)(void*, int, bool, bool);
typedef void (SYSV* PFN_rmsq)(void*, bool);
typedef void (SYSV* PFN_rmarmy)(void*, bool, bool);
typedef void* (SYSV* PFN_army)(int);
typedef void* (SYSV* PFN_opnew)(size_t);
typedef void* (SYSV* PFN_data)(int, int);
typedef bool (SYSV* PFN_class)(int, int);
static PFN_squad f_squad; static PFN_addsq f_addsquad; static PFN_rmsq f_rmsquad; static PFN_rmarmy f_rmarmy; static PFN_army f_army;
static PFN_opnew f_opnew; static PFN_data f_data; static PFN_class f_class; static uint8_t* p_squads = nullptr; static bool g158_ok = false;
static int squad_type(uint8_t* s) { return *(int*)(s + *(int64_t*)(*(uint8_t**)s - 0x18) + 8); }
static std::vector<uint8_t*> squads_of(int team) {
    std::vector<uint8_t*> v;
    for (uint8_t* n = *(uint8_t**)(p_squads + 8); n && n != p_squads; n = *(uint8_t**)(n + 8)) { uint8_t* s = *(uint8_t**)(n + 0x10); if (*(int*)(s + 0x6cc) == team) v.push_back(s); }
    return v;
}
static std::string describe(int team) {
    std::string r;
    for (uint8_t* s : squads_of(team)) {
        const int t = squad_type(s); const uint8_t* d = (const uint8_t*)f_data(t, team); char b[64];
        snprintf(b, sizeof b, " %d(%.0f/%.0f)", t, d ? *(const float*)(d + 0x78) : -1.f, d ? *(const float*)(d + 0x7c) : -1.f); r += b;
    }
    return r;
}
static void apply_troops() {
    if (!g158_ok) return;
    check_sides(g_keys[K_MAP].value, true);
    for (int i = 0; i < 2; ++i) {
        const int team = i + 1; const std::vector<uint8_t*> old = squads_of(team);
        if (!g_side[i].chosen()) { slog("G15.8a %s: drawn by the game:%s", kSideName[i], describe(team).c_str()); continue; }
        int army = -1;
        for (uint8_t* s : old) { const int t = squad_type(s); if (!f_class(t, 0x2715) && !f_class(t, 0x2712) && !f_class(t, 0x2713)) { army = *(int*)(s + 0x73c); break; } }
        if (army < 0) { slog("G15.8a ERROR: %s: the game drew no army to receive the list -> draw kept", kSideName[i]); continue; }
        slog("G15.8a %s: the game had drawn:%s", kSideName[i], describe(team).c_str());
        for (auto& q : g_side[i].list) for (int n = 0; n < q.second; ++n) {
            void* s = f_opnew(0x9a8); f_squad(s, q.first->id, team); f_addsquad(s, q.first->kind == LAND ? army : -1, false, false);
        }
        for (uint8_t* s : old) {
            const int t = squad_type(s), a = *(int*)(s + 0x73c); if (f_class(t, 0x2715)) continue;   // the heroes stay
            f_rmsquad(s, false);
            if (a != army) if (void* m = f_army(a)) f_rmarmy(m, false, false);                       // the loose army of a drawn airship or ship
        }
        slog("G15.8a %s: list applied, type(soldiers in the field/with replacements):%s", kSideName[i], describe(team).c_str());
    }
}
static void g158_install(uint64_t (*find)(const char*)) {
    struct { const char* n; uint64_t at; void** p; } s[] = {{"_ZN5SquadC1Eii", 0xf044c0, (void**)&f_squad}, {"_ZN6Player8addSquadEP5Squadibb", 0xf28eb0, (void**)&f_addsquad},
        {"_ZN6Player11removeSquadEP5Squadb", 0xf2ab30, (void**)&f_rmsquad}, {"_ZN6Player10removeArmyEP4Armybb", 0xf2a3f0, (void**)&f_rmarmy}, {"_ZN6Player7getArmyEi", 0xf2a340, (void**)&f_army},
        {"_Znwm", 0x14d9eb0, (void**)&f_opnew}, {"_ZN4Game7getDataEii", 0x132b7a0, (void**)&f_data}, {"_ZN4Game18unitIsClassifiedAsEii", 0x1314460, (void**)&f_class},
        {"_ZN6Player6squadsE", 0x18323c8, (void**)&p_squads}};
    g158_ok = true;
    for (auto& k : s) { *k.p = (void*)find(k.n); if (!*k.p || off(*k.p) != k.at) { g158_ok = false; slog("G15.8a: %s is not at the expected address", k.n); } }
    slog("G15.8a troops from the file: %s", g158_ok ? "ready (aliados / inimigos, up to 5 squads, 4 infantry, 3 artillery, 3 vehicles)" : "NOT installed; every side is drawn by the game");
}
