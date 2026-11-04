// IHTP solver: simulated annealing over patients + nurse assignments
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

static int WH_CAP = 2000, WH_GEN = 2000, WH_MIN = 200;

struct Inst {
  int D, SH, S, R, T, U, N, P, O, PO, G, K;
  int w_age, w_sk, w_cc, w_wl, w_open, w_tr, w_delay, w_uns;
  vector<string> shiftNames, roomId, otId, nurseId, pid;
  vector<int> roomCap;
  vector<vector<int>> otAvail, surgMax;  // [t][d], [u][d]
  vector<int> nurseSkill;
  vector<vector<int>> maxLoad;  // [n][s], -1 if not working
  vector<vector<int>> availN;   // [s] -> nurses
  // persons
  vector<int> gender, age, los, mand, rel, last, dur, surg;
  vector<vector<int>> wl, sk, compRooms;
  vector<int> occRoom;
  vector<vector<int>> surgPat;
  vector<vector<char>> comp;
  bool ok(int p, int r) const { return comp[p][r]; }
};
Inst I;

static void readInst(const string& fn) {
  ifstream is(fn);
  json j; is >> j;
  I.D = j["days"]; I.K = j["skill_levels"];
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  I.SH = I.shiftNames.size(); I.S = I.D * I.SH;
  vector<string> ages; for (auto& a : j["age_groups"]) ages.push_back(a);
  I.G = ages.size();
  auto& w = j["weights"];
  I.w_age = w["room_mixed_age"]; I.w_sk = w["room_nurse_skill"]; I.w_cc = w["continuity_of_care"];
  I.w_wl = w["nurse_eccessive_workload"]; I.w_open = w["open_operating_theater"]; I.w_tr = w["surgeon_transfer"];
  I.w_delay = w["patient_delay"]; I.w_uns = w["unscheduled_optional"];
  map<string,int> roomIdx, surgIdx, otIdx, shIdx, ageIdx;
  for (int i = 0; i < I.SH; i++) shIdx[I.shiftNames[i]] = i;
  for (int i = 0; i < I.G; i++) ageIdx[ages[i]] = i;
  for (auto& r : j["rooms"]) { roomIdx[r["id"]] = I.roomId.size(); I.roomId.push_back(r["id"]); I.roomCap.push_back(r["capacity"]); }
  I.R = I.roomId.size();
  for (auto& t : j["operating_theaters"]) { otIdx[t["id"]] = I.otId.size(); I.otId.push_back(t["id"]); I.otAvail.push_back(t["availability"].get<vector<int>>()); }
  I.T = I.otId.size();
  for (auto& u : j["surgeons"]) { surgIdx[u["id"]] = I.surgMax.size(); I.surgMax.push_back(u["max_surgery_time"].get<vector<int>>()); }
  I.U = I.surgMax.size();
  I.availN.assign(I.S, {});
  for (auto& n : j["nurses"]) {
    int id = I.nurseId.size(); I.nurseId.push_back(n["id"]); I.nurseSkill.push_back(n["skill_level"]);
    vector<int> ml(I.S, -1);
    for (auto& ws : n["working_shifts"]) { int s = (int)ws["day"] * I.SH + shIdx[ws["shift"]]; ml[s] = ws["max_load"]; I.availN[s].push_back(id); }
    I.maxLoad.push_back(ml);
  }
  I.N = I.nurseId.size();
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.PO = I.P + I.O;
  for (auto& p : j["patients"]) {
    I.pid.push_back(p["id"]);
    I.gender.push_back(p["gender"] == "A" ? 0 : 1);
    I.age.push_back(ageIdx[p["age_group"]]);
    I.los.push_back(p["length_of_stay"]);
    bool m = p["mandatory"]; I.mand.push_back(m);
    I.rel.push_back(p["surgery_release_day"]);
    int last = m ? (int)p["surgery_due_day"] : I.D - 1; I.last.push_back(min(last, I.D - 1));
    I.dur.push_back(p["surgery_duration"]); I.surg.push_back(surgIdx[p["surgeon_id"]]);
    I.wl.push_back(p["workload_produced"].get<vector<int>>()); I.sk.push_back(p["skill_level_required"].get<vector<int>>());
    set<int> inc; for (auto& r : p["incompatible_room_ids"]) inc.insert(roomIdx[r]);
    vector<int> cr; for (int r = 0; r < I.R; r++) if (!inc.count(r)) cr.push_back(r);
    I.compRooms.push_back(cr); I.occRoom.push_back(-1);
  }
  I.comp.assign(I.P, vector<char>(I.R, 0));
  for (int p = 0; p < I.P; p++) for (int r : I.compRooms[p]) I.comp[p][r] = 1;
  I.surgPat.assign(I.U, {});
  for (int p = 0; p < I.P; p++) I.surgPat[I.surg[p]].push_back(p);
  for (auto& p : j["occupants"]) {
    I.pid.push_back(p["id"]);
    I.gender.push_back(p["gender"] == "A" ? 0 : 1);
    I.age.push_back(ageIdx[p["age_group"]]);
    I.los.push_back(p["length_of_stay"]);
    I.mand.push_back(1); I.rel.push_back(0); I.last.push_back(0); I.dur.push_back(0); I.surg.push_back(-1);
    I.wl.push_back(p["workload_produced"].get<vector<int>>()); I.sk.push_back(p["skill_level_required"].get<vector<int>>());
    I.compRooms.push_back({}); I.occRoom.push_back(roomIdx[p["room_id"]]);
  }
}

struct State {
  int D, SH, S;
  vector<int> day, room, ot;
  vector<vector<int>> rd;        // [r*D+d] persons
  vector<int> cntA, cntB;        // [r*D+d]
  vector<int> ageCnt;            // [(r*D+d)*G+g]
  vector<int> rn;                // [r*S+s]
  vector<int> load;              // [n*S+s]
  vector<vector<pair<int,int>>> pn;
  vector<int> otLoad, otCnt;     // [t*D+d]
  vector<int> sLoad, sNum, sOT;  // [u*D+d], [u*D+d], [(u*D+d)*T+t]
  long long cost = 0, hard = 0;
  double hwm = 1.0;
  mt19937_64 rng;

  int rnd(int n) { return (int)(rng() % (uint64_t)n); }
  double rnd01() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }

  void init(uint64_t seed) {
    rng.seed(seed);
    D = I.D; SH = I.SH; S = I.S;
    day.assign(I.PO, -1); room.assign(I.PO, -1); ot.assign(I.PO, -1);
    rd.assign(I.R * D, {}); cntA.assign(I.R * D, 0); cntB.assign(I.R * D, 0); ageCnt.assign(I.R * D * I.G, 0);
    rn.assign(I.R * S, -1); load.assign(I.N * S, 0); pn.assign(I.PO, {});
    otLoad.assign(I.T * D, 0); otCnt.assign(I.T * D, 0);
    sLoad.assign(I.U * D, 0); sNum.assign(I.U * D, 0); sOT.assign(I.U * D * I.T, 0);
    cost = 0; hard = 0;
    for (int p = 0; p < I.P; p++) if (!I.mand[p]) cost += I.w_uns;
    for (int r = 0; r < I.R; r++) for (int s = 0; s < S; s++) {
      auto& av = I.availN[s];
      rn[r * S + s] = av.empty() ? -1 : av[rnd(av.size())];
    }
    for (int p = I.P; p < I.PO; p++) insert(p, 0, I.occRoom[p], -1);
  }
  inline int rdCost(int r, int d) const {
    int idx = r * D + d; int sz = rd[idx].size(); if (!sz) return 0;
    int c = WH_CAP * max(0, sz - I.roomCap[r]) + WH_GEN * min(cntA[idx], cntB[idx]);
    int mn = -1, mx = -1;
    for (int g = 0; g < I.G; g++) if (ageCnt[idx * I.G + g]) { if (mn < 0) mn = g; mx = g; }
    return c + I.w_age * (mx - mn);
  }
  inline int rdHard(int r, int d) const {
    int idx = r * D + d; int sz = rd[idx].size();
    return WH_CAP * max(0, sz - I.roomCap[r]) + WH_GEN * min(cntA[idx], cntB[idx]);
  }
  inline int exc(int n, int s) const { return I.w_wl * max(0, load[n * S + s] - I.maxLoad[n][s]); }
  inline int otC(int t, int d, int& h) const {
    int i = t * D + d; int ov = max(0, otLoad[i] - I.otAvail[t][d]); h = WH_MIN * ov;
    return h + (otCnt[i] > 0 ? I.w_open : 0);
  }
  inline int suC(int u, int d, int& h) const {
    int i = u * D + d; int ov = max(0, sLoad[i] - I.surgMax[u][d]); h = WH_MIN * ov;
    return h + I.w_tr * max(0, sNum[i] - 1);
  }
  inline int addPN(int p, int n) {
    for (auto& x : pn[p]) if (x.first == n) { x.second++; return 0; }
    pn[p].push_back({n, 1}); return 1;
  }
  inline int remPN(int p, int n) {
    auto& v = pn[p];
    for (size_t i = 0; i < v.size(); i++) if (v[i].first == n) {
      if (--v[i].second == 0) { v[i] = v.back(); v.pop_back(); return -1; }
      return 0;
    }
    return 0;
  }
  // insert person p; returns delta, updates cost/hard
  double insert(int p, int d, int r, int t) {
    long long dl = 0, dh = 0;
    day[p] = d; room[p] = r; ot[p] = t;
    int e = min(D, d + I.los[p]);
    const auto& wl = I.wl[p]; const auto& sk = I.sk[p];
    for (int dd = d; dd < e; dd++) {
      int idx = r * D + dd;
      int b = rdCost(r, dd), bh = rdHard(r, dd);
      rd[idx].push_back(p); (I.gender[p] ? cntB : cntA)[idx]++; ageCnt[idx * I.G + I.age[p]]++;
      dl += rdCost(r, dd) - b; dh += rdHard(r, dd) - bh;
      for (int k = 0; k < SH; k++) {
        int s = dd * SH + k, rel = s - d * SH; int n = rn[r * S + s];
        int eb = exc(n, s); load[n * S + s] += wl[rel]; dl += exc(n, s) - eb;
        dl += I.w_sk * max(0, sk[rel] - I.nurseSkill[n]);
        dl += I.w_cc * addPN(p, n);
      }
    }
    if (p < I.P) {
      int u = I.surg[p], h1, h2;
      int b = otC(t, d, h1); otLoad[t * D + d] += I.dur[p]; otCnt[t * D + d]++; dl += otC(t, d, h2) - b; dh += h2 - h1;
      b = suC(u, d, h1); int i = u * D + d; sLoad[i] += I.dur[p]; if (sOT[i * I.T + t]++ == 0) sNum[i]++; dl += suC(u, d, h2) - b; dh += h2 - h1;
      dl += I.w_delay * (d - I.rel[p]);
      if (!I.mand[p]) dl -= I.w_uns;
    }
    cost += dl; hard += dh; return dl + (hwm - 1.0) * dh;
  }
  double remove(int p) {
    long long dl = 0, dh = 0;
    int d = day[p], r = room[p], t = ot[p];
    int e = min(D, d + I.los[p]);
    const auto& wl = I.wl[p]; const auto& sk = I.sk[p];
    for (int dd = d; dd < e; dd++) {
      int idx = r * D + dd;
      int b = rdCost(r, dd), bh = rdHard(r, dd);
      auto& v = rd[idx]; for (size_t i = 0; i < v.size(); i++) if (v[i] == p) { v[i] = v.back(); v.pop_back(); break; }
      (I.gender[p] ? cntB : cntA)[idx]--; ageCnt[idx * I.G + I.age[p]]--;
      dl += rdCost(r, dd) - b; dh += rdHard(r, dd) - bh;
      for (int k = 0; k < SH; k++) {
        int s = dd * SH + k, rel = s - d * SH; int n = rn[r * S + s];
        int eb = exc(n, s); load[n * S + s] -= wl[rel]; dl += exc(n, s) - eb;
        dl -= I.w_sk * max(0, sk[rel] - I.nurseSkill[n]);
        dl += I.w_cc * remPN(p, n);
      }
    }
    if (p < I.P) {
      int u = I.surg[p], h1, h2;
      int b = otC(t, d, h1); otLoad[t * D + d] -= I.dur[p]; otCnt[t * D + d]--; dl += otC(t, d, h2) - b; dh += h2 - h1;
      b = suC(u, d, h1); int i = u * D + d; sLoad[i] -= I.dur[p]; if (--sOT[i * I.T + t] == 0) sNum[i]--; dl += suC(u, d, h2) - b; dh += h2 - h1;
      dl -= I.w_delay * (d - I.rel[p]);
      if (!I.mand[p]) dl += I.w_uns;
    }
    day[p] = -1; room[p] = -1; ot[p] = -1;
    cost += dl; hard += dh; return dl + (hwm - 1.0) * dh;
  }
  long long setNurse(int r, int s, int n2) {
    int n1 = rn[r * S + s]; if (n1 == n2) return 0;
    int d = s / SH; long long dl = 0;
    const auto& v = rd[r * D + d];
    int L = 0;
    for (int p : v) {
      int rel = s - day[p] * SH;
      L += I.wl[p][rel];
      int q = I.sk[p][rel];
      dl += I.w_sk * (max(0, q - I.nurseSkill[n2]) - max(0, q - I.nurseSkill[n1]));
      dl += I.w_cc * (remPN(p, n1) + addPN(p, n2));
    }
    if (L) {
      int b = exc(n1, s) + exc(n2, s);
      load[n1 * S + s] -= L; load[n2 * S + s] += L;
      dl += exc(n1, s) + exc(n2, s) - b;
    }
    rn[r * S + s] = n2;
    cost += dl; return dl;
  }
  // full recomputation for verification
  long long fullCost(long long& h) const {
    long long c = 0; h = 0;
    for (int r = 0; r < I.R; r++) for (int d = 0; d < D; d++) { c += rdCost(r, d); h += rdHard(r, d); }
    vector<int> ld(I.N * S, 0);
    for (int p = 0; p < I.PO; p++) {
      if (day[p] < 0) { if (!I.mand[p]) c += I.w_uns; else h += 100000; continue; }
      int d = day[p], r = room[p], e = min(D, d + I.los[p]);
      set<int> ns;
      for (int s = d * SH; s < e * SH; s++) {
        int n = rn[r * S + s], rel = s - d * SH; ns.insert(n);
        ld[n * S + s] += I.wl[p][rel]; c += I.w_sk * max(0, I.sk[p][rel] - I.nurseSkill[n]);
      }
      c += I.w_cc * ns.size();
      if (p < I.P) c += I.w_delay * (d - I.rel[p]);
    }
    for (int n = 0; n < I.N; n++) for (int s = 0; s < S; s++) if (I.maxLoad[n][s] >= 0) c += I.w_wl * max(0, ld[n * S + s] - I.maxLoad[n][s]);
    for (int t = 0; t < I.T; t++) for (int d = 0; d < D; d++) { int hh; c += otC(t, d, hh); h += hh; }
    for (int u = 0; u < I.U; u++) for (int d = 0; d < D; d++) { int hh; c += suC(u, d, hh); h += hh; }
    return c;
  }
};

struct Sol { vector<int> day, room, ot, rn; long long cost = LLONG_MAX; };

static double TLIM;
static double HWMIN = 0.3, HWMAX = 50;
static int NRATIO = 50, SKIPE = 1, REP = 75, REPALL = 0;
static chrono::steady_clock::time_point T0;
static double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

struct Solver {
  State st; Sol best; long long iters = 0;
  void save() { best.day = st.day; best.room = st.room; best.ot = st.ot; best.rn = st.rn; best.cost = st.cost; }

  vector<pair<int,int>> ch;
  long long repair(int p) {
    ch.clear(); double tot = 0;
    int d = st.day[p], r = st.room[p], e = min(st.D, d + I.los[p]);
    vector<int> cand;
    for (int dd = d; dd < e; dd++) {
      if (!REPALL && st.rd[r * st.D + dd].size() != 1) continue;
      for (int k = 0; k < st.SH; k++) {
        int s = dd * st.SH + k, cur = st.rn[r * st.S + s];
        cand.clear(); for (auto& x : st.pn[p]) if (x.first != cur && I.maxLoad[x.first][s] >= 0) cand.push_back(x.first);
        double bd = 0; int bn = -1;
        for (int n : cand) { double dl = st.setNurse(r, s, n); st.setNurse(r, s, cur); if (dl < bd) { bd = dl; bn = n; } }
        if (bn >= 0) { ch.push_back({s, cur}); tot += st.setNurse(r, s, bn); }
      }
    }
    return tot;
  }
  void polish() {
    for (int pass = 0; pass < 10; pass++) {
      bool imp = false;
      for (int r = 0; r < I.R; r++) for (int s = 0; s < st.S; s++) {
        if (elapsed() > TLIM * 0.985 - 0.5) return;
        if (st.rd[r * st.D + s / st.SH].empty()) continue;
        int cur = st.rn[r * st.S + s];
        for (int n : I.availN[s]) {
          if (n == cur) continue;
          double dl = st.setNurse(r, s, n);
          if (dl < -1e-9) { cur = n; imp = true; } else st.setNurse(r, s, cur);
        }
      }
      for (int p = 0; p < I.P; p++) {
        if (st.day[p] < 0) continue;
        int od = st.day[p], orr = st.room[p], ot = st.ot[p];
        for (int r : I.compRooms[p]) {
          if (r == st.room[p]) continue;
          int cr = st.room[p];
          double dl = st.remove(p) + st.insert(p, od, r, ot);
          if (dl < -1e-9 && st.hard == 0) imp = true; else { st.remove(p); st.insert(p, od, cr, ot); }
        }
        (void)orr;
      }
      if (st.hard == 0 && st.cost < best.cost) save();
      if (!imp) break;
    }
  }
  void unrepair(int p, int r) { for (int j = (int)ch.size() - 1; j >= 0; j--) st.setNurse(r, ch[j].first, ch[j].second); }
  int pickOT(int p, int d) {
    // prefer OT the surgeon uses that day, or an open OT
    int u = I.surg[p];
    int c = st.rnd(10);
    if (c < 4) { for (int k = 0; k < I.T; k++) { int t = (k + st.rnd(I.T)) % I.T; if (st.sOT[(u * st.D + d) * I.T + t]) return t; } }
    if (c < 8) { int t0 = st.rnd(I.T); for (int k = 0; k < I.T; k++) { int t = (k + t0) % I.T; if (st.otCnt[t * st.D + d]) return t; } }
    return st.rnd(I.T);
  }
  // greedy best insertion
  void greedyInsert(int p) {
    double bestD = 1e18; int bd = -1, br = -1, bt = -1;
    for (int d = I.rel[p]; d <= I.last[p]; d++) {
      // best OT for this day
      long long bo = LLONG_MAX; int tb = 0;
      for (int t = 0; t < I.T; t++) {
        int u = I.surg[p], h1, h2; long long b = st.otC(t, d, h1) + st.suC(u, d, h1);
        st.otLoad[t * st.D + d] += I.dur[p]; st.otCnt[t * st.D + d]++; int i = u * st.D + d; st.sLoad[i] += I.dur[p]; if (st.sOT[i * I.T + t]++ == 0) st.sNum[i]++;
        long long a = st.otC(t, d, h2) + st.suC(u, d, h2);
        st.otLoad[t * st.D + d] -= I.dur[p]; st.otCnt[t * st.D + d]--; st.sLoad[i] -= I.dur[p]; if (--st.sOT[i * I.T + t] == 0) st.sNum[i]--;
        if (a - b < bo) { bo = a - b; tb = t; }
      }
      for (int r : I.compRooms[p]) {
        double dl = st.insert(p, d, r, tb); st.remove(p);
        if (dl < bestD) { bestD = dl; bd = d; br = r; bt = tb; }
      }
    }
    if (bd >= 0 && (I.mand[p] || bestD < 0)) st.insert(p, bd, br, bt);
  }
  void construct() {
    vector<int> ord;
    for (int p = 0; p < I.P; p++) ord.push_back(p);
    shuffle(ord.begin(), ord.end(), st.rng);
    stable_sort(ord.begin(), ord.end(), [](int a, int b) { if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b]; return I.last[a] - I.rel[a] < I.last[b] - I.rel[b]; });
    for (int p : ord) greedyInsert(p);
  }
  void run(double tlim, double start, double dur, double Tstart, double Tend) {
    double T = Tstart; long long it = 0;
    vector<int> sched; // not maintained; random sampling
    while (true) {
      if ((it & 255) == 0) {
        double el = elapsed(); if (el >= tlim) break;
        double f = (el - start) / dur; T = Tstart * pow(Tend / Tstart, f);
        if ((it & 16383) == 0) { if (st.hard > 0) st.hwm = min(HWMAX, st.hwm * 1.1); else st.hwm = max(HWMIN, st.hwm / 1.1); }
      }
      it++;
      long long c0 = st.cost, h0 = st.hard;
      int mv = st.rnd(100);
      if (mv < NRATIO) {
        // nurse moves
        int r = st.rnd(I.R), s = st.rnd(st.S);
        if (SKIPE) for (int tries = 0; tries < 4 && st.rd[r * st.D + s / st.SH].empty(); tries++) r = st.rnd(I.R);
        int cur = st.rn[r * st.S + s];
        auto& av = I.availN[s]; if (av.size() < 2) continue;
        int typ = st.rnd(5);
        if (typ == 3) {
          auto& v = st.rd[r * st.D + s / st.SH]; if (v.empty()) continue;
          int p = v[st.rnd(v.size())]; auto& pv = st.pn[p];
          int n2 = pv[st.rnd(pv.size())].first; if (n2 == cur || I.maxLoad[n2][s] < 0) continue;
          double dl = st.setNurse(r, s, n2);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) st.setNurse(r, s, cur);
        } else if (typ == 4) {
          int r2 = st.rnd(I.R); if (r2 == r) continue;
          int len = 2 + st.rnd(5);
          double dl = 0; int cnt = 0;
          for (int j = 0, ss = s; j < len && ss < st.S; j++, ss += st.SH) {
            int a = st.rn[r * st.S + ss], b = st.rn[r2 * st.S + ss];
            dl += st.setNurse(r, ss, b) + st.setNurse(r2, ss, a); cnt++;
          }
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) {
            for (int j = 0, ss = s; j < cnt; j++, ss += st.SH) {
              int a = st.rn[r * st.S + ss], b = st.rn[r2 * st.S + ss];
              st.setNurse(r, ss, b); st.setNurse(r2, ss, a);
            }
          }
        } else if (typ == 0) {
          int n2 = av[st.rnd(av.size())]; if (n2 == cur) continue;
          double dl = st.setNurse(r, s, n2);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) st.setNurse(r, s, cur);
        } else if (typ == 1) {
          int r2 = st.rnd(I.R); int n2 = st.rn[r2 * st.S + s]; if (n2 == cur) continue;
          double dl = st.setNurse(r, s, n2) + st.setNurse(r2, s, cur);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) { st.setNurse(r2, s, n2); st.setNurse(r, s, cur); }
        } else {
          // propagate a nurse along neighbouring shifts of same type in room
          int n = (st.rnd(2) == 0) ? cur : av[st.rnd(av.size())];
          int len = 1 + st.rnd(6); int dir = st.rnd(2) ? 1 : -1;
          int startS = s;
          static thread_local vector<pair<int,int>> ch; ch.clear();
          double dl = 0;
          for (int j = 0, ss = startS; j < len && ss >= 0 && ss < st.S; j++, ss += dir * st.SH) {
            if (I.maxLoad[n][ss] < 0) break;
            int o = st.rn[r * st.S + ss]; if (o == n) continue;
            ch.push_back({ss, o}); dl += st.setNurse(r, ss, n);
          }
          if (ch.empty()) continue;
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) for (int j = ch.size() - 1; j >= 0; j--) st.setNurse(r, ch[j].first, ch[j].second);
        }
      } else {
        int p = st.rnd(I.P);
        int typ = st.rnd(100);
        int od = st.day[p], orr = st.room[p], ot = st.ot[p];
        if (od < 0) {
          // insert
          int d = I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1);
          int r = I.compRooms[p][st.rnd(I.compRooms[p].size())];
          int t = pickOT(p, d);
          double dl = st.insert(p, d, r, t);
          bool rep = st.rnd(100) < REP; if (rep) dl += repair(p);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) { if (rep) unrepair(p, r); st.remove(p); }
          goto done;
        }
        if (typ < 5) {
          if (I.mand[p]) continue;
          double dl = st.remove(p);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) st.insert(p, od, orr, ot);
        } else if (typ < 25) {
          int r = I.compRooms[p][st.rnd(I.compRooms[p].size())]; if (r == orr) continue;
          double dl = st.remove(p) + st.insert(p, od, r, ot);
          bool rep = st.rnd(100) < REP; if (rep) dl += repair(p);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) { if (rep) unrepair(p, r); st.remove(p); st.insert(p, od, orr, ot); }
        } else if (typ < 40) {
          int t = pickOT(p, od); if (t == ot) continue;
          double dl = st.remove(p) + st.insert(p, od, orr, t);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) { st.remove(p); st.insert(p, od, orr, ot); }
        } else if (typ < 60) {
          int d = od + (st.rnd(2) ? 1 : -1) * (1 + st.rnd(2)); if (d < I.rel[p] || d > I.last[p]) continue;
          int t = st.rnd(2) ? ot : pickOT(p, d);
          double dl = st.remove(p) + st.insert(p, d, orr, t);
          bool rep = st.rnd(100) < REP; if (rep) dl += repair(p);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) { if (rep) unrepair(p, orr); st.remove(p); st.insert(p, od, orr, ot); }
        } else if (typ < 75) {
          int d = I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1);
          int r = I.compRooms[p][st.rnd(I.compRooms[p].size())];
          int t = pickOT(p, d);
          if (d == od && r == orr && t == ot) continue;
          double dl = st.remove(p) + st.insert(p, d, r, t);
          bool rep = st.rnd(100) < REP; if (rep) dl += repair(p);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) { if (rep) unrepair(p, r); st.remove(p); st.insert(p, od, orr, ot); }
        } else if (typ < 90) {
          // swap rooms with another scheduled patient overlapping
          int q;
          if (st.rnd(2)) {
            int dd = od + st.rnd(max(1, min(st.D, od + I.los[p]) - od)); int r2 = st.rnd(I.R);
            auto& v = st.rd[r2 * st.D + dd]; if (v.empty()) continue;
            q = v[st.rnd(v.size())]; if (q >= I.P) continue;
          } else q = st.rnd(I.P);
          if (q == p || st.day[q] < 0) continue;
          int qr = st.room[q]; if (qr == orr) continue;
          if (!I.ok(p, qr)) continue;
          if (!I.ok(q, orr)) continue;
          int qd = st.day[q], qt = st.ot[q];
          double dl = st.remove(p) + st.remove(q) + st.insert(p, od, qr, ot) + st.insert(q, qd, orr, qt);
          if (dl > 0 && st.rnd01() >= exp(-dl / T)) { st.remove(p); st.remove(q); st.insert(p, od, orr, ot); st.insert(q, qd, qr, qt); }
        } else {
          // swap: unscheduled optional q takes p's slot (p removed if optional) or swap days of two patients
          int q; if (st.rnd(2)) { auto& sp = I.surgPat[I.surg[p]]; q = sp[st.rnd(sp.size())]; } else q = st.rnd(I.P);
          if (q == p) continue;
          int qd = st.day[q];
          if (qd < 0) {
            if (I.mand[p]) continue;
            int nd = od + (st.rnd(3) ? 0 : st.rnd(5) - 2);
            if (nd < I.rel[q] || nd > I.last[q]) continue;
            if (!I.ok(q, orr)) continue;
            double dl = st.remove(p); dl += st.insert(q, nd, orr, st.rnd(2) ? ot : pickOT(q, nd));
            if (dl > 0 && st.rnd01() >= exp(-dl / T)) { st.remove(q); st.insert(p, od, orr, ot); }
          } else {
            if (qd == od) continue;
            if (qd < I.rel[p] || qd > I.last[p] || od < I.rel[q] || od > I.last[q]) continue;
            int qr = st.room[q], qt = st.ot[q];
            int npr = orr, nqr = qr;
            if (st.rnd(2) && qr != orr && I.ok(p, qr)
                && I.ok(q, orr)) { npr = qr; nqr = orr; }
            double dl = st.remove(p) + st.remove(q) + st.insert(p, qd, npr, qt) + st.insert(q, od, nqr, ot);
            if (dl > 0 && st.rnd01() >= exp(-dl / T)) { st.remove(p); st.remove(q); st.insert(p, od, orr, ot); st.insert(q, qd, qr, qt); }
          }
        }
      }
    done:
      if (st.hard == 0 && st.cost < best.cost) save();
    }
    iters += it;
  }
};

static void writeSol(const Sol& b, const string& fn) {
  json out; out["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json jp; jp["id"] = I.pid[p];
    if (b.day[p] < 0) jp["admission_day"] = "none";
    else { jp["admission_day"] = b.day[p]; jp["room"] = I.roomId[b.room[p]]; jp["operating_theater"] = I.otId[b.ot[p]]; }
    out["patients"].push_back(jp);
  }
  out["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json jn; jn["id"] = I.nurseId[n]; jn["assignments"] = json::array();
    for (int s = 0; s < I.S; s++) if (I.maxLoad[n][s] >= 0) {
      json a; a["day"] = s / I.SH; a["shift"] = I.shiftNames[s % I.SH]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (b.rn[r * I.S + s] == n) a["rooms"].push_back(I.roomId[r]);
      jn["assignments"].push_back(a);
    }
    out["nurses"].push_back(jn);
  }
  ofstream os(fn); os << out.dump(1) << endl;
}

int main(int argc, char** argv) {
  T0 = chrono::steady_clock::now();
  if (argc < 5) { cerr << "usage: ihtp inst sol time seed\n"; return 1; }
  readInst(argv[1]);
  TLIM = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  double tl = max(0.5, TLIM * 0.97 - 1.0);
  int NT = getenv("NT") ? atoi(getenv("NT")) : 4;
  vector<Solver> sv(NT);
  double ts = getenv("TS") ? atof(getenv("TS")) : 30.0, te = getenv("TE") ? atof(getenv("TE")) : 0.5;
  if (getenv("NR")) NRATIO = atoi(getenv("NR"));
  if (getenv("REP")) REP = atoi(getenv("REP"));
  if (getenv("HWMIN")) HWMIN = atof(getenv("HWMIN"));
  if (getenv("WCAP")) WH_CAP = WH_GEN = atoi(getenv("WCAP"));
  if (getenv("WMIN")) WH_MIN = atoi(getenv("WMIN"));
  if (getenv("HWMAX")) HWMAX = atof(getenv("HWMAX"));
  if (getenv("REPALL")) REPALL = atoi(getenv("REPALL"));
  if (getenv("SK")) SKIPE = atoi(getenv("SK"));
  int PH = getenv("PH") ? atoi(getenv("PH")) : 20;
  {
    vector<thread> th;
    for (int i = 0; i < NT; i++) th.emplace_back([&, i]() {
      sv[i].st.init(seed * 1000003ULL + i * 7919ULL + 1);
      sv[i].construct();
      if (sv[i].st.hard == 0) sv[i].save();
    });
    for (auto& t : th) t.join();
  }
  double gs = elapsed(), gd = max(0.1, tl - gs);
  for (int ph = 0; ph < PH; ph++) {
    double pe = gs + gd * (ph + 1) / PH;
    vector<thread> th;
    for (int i = 0; i < NT; i++) th.emplace_back([&, i]() { sv[i].run(pe, gs, gd, ts, te); });
    for (auto& t : th) t.join();
    if (ph + 1 < PH) {
      int b = 0;
      for (int i = 1; i < NT; i++) if (sv[i].st.hard * 1000000LL + sv[i].st.cost < sv[b].st.hard * 1000000LL + sv[b].st.cost) b = i;
      for (int i = 0; i < NT; i++) if (i != b) { auto rng = sv[i].st.rng; sv[i].st = sv[b].st; sv[i].st.rng = rng; }
      if (getenv("VERB")) cerr << "phase " << ph << " t=" << elapsed() << " cur " << sv[b].st.cost << " hard " << sv[b].st.hard << "\n";
    }
  }
  int bi = -1;
  {
    vector<thread> th;
    for (int i = 0; i < NT; i++) th.emplace_back([&, i]() { sv[i].polish(); });
    for (auto& t : th) t.join();
  }
  for (int i = 0; i < NT; i++) {
    long long h; long long fc = sv[i].st.fullCost(h);
    cerr << "thread " << i << " iters " << sv[i].iters << " best " << sv[i].best.cost << " cur " << sv[i].st.cost << " full " << fc << " hard " << sv[i].st.hard << "/" << h << "\n";
    if (sv[i].best.cost < LLONG_MAX && (bi < 0 || sv[i].best.cost < sv[bi].best.cost)) bi = i;
  }
  if (bi < 0) { // no feasible: write current of thread 0
    sv[0].save(); bi = 0;
  }
  writeSol(sv[bi].best, argv[2]);
  cerr << "final " << sv[bi].best.cost << "\n";
  return 0;
}
