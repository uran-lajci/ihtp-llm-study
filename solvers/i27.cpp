// IHTP solver: simulated annealing over full solution (patients + nurse-room assignments)
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static chrono::steady_clock::time_point T_START;
static double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T_START).count(); }

struct Inst {
  int D, S, R, T, NS, N, P, O, E, AG, SPD;
  ll w[8];
  vector<string> shiftNames, roomId, otId, nurseId, patId;
  vector<int> cap;
  vector<vector<int>> otAvail, surgMax; // [t][d], [s][d]
  vector<int> nskill; vector<vector<int>> nmax; // nmax[n][s] -1 if not working
  vector<vector<int>> working; // per shift list of nurses
  // entities
  vector<int> gender, age, los, mand, rel, last, dur, surg;
  vector<vector<int>> wl, sk;
  vector<vector<char>> compat; vector<vector<int>> compatList;
  vector<int> occRoom;
  void load(const string& fn) {
    ifstream f(fn); json j; f >> j;
    D = j["days"]; SPD = j["shift_types"].size(); S = D * SPD;
    for (auto& s : j["shift_types"]) shiftNames.push_back(s);
    map<string,int> agm; AG = j["age_groups"].size();
    for (int i = 0; i < AG; i++) agm[j["age_groups"][i]] = i;
    const char* wn[8] = {"room_mixed_age","room_nurse_skill","continuity_of_care","nurse_eccessive_workload","open_operating_theater","surgeon_transfer","patient_delay","unscheduled_optional"};
    for (int i = 0; i < 8; i++) w[i] = j["weights"][wn[i]];
    map<string,int> rm, tm, sm;
    R = j["rooms"].size();
    for (int i = 0; i < R; i++) { roomId.push_back(j["rooms"][i]["id"]); rm[roomId[i]] = i; cap.push_back(j["rooms"][i]["capacity"]); }
    T = j["operating_theaters"].size();
    for (int i = 0; i < T; i++) { otId.push_back(j["operating_theaters"][i]["id"]); tm[otId[i]] = i; otAvail.push_back(j["operating_theaters"][i]["availability"].get<vector<int>>()); }
    NS = j["surgeons"].size();
    for (int i = 0; i < NS; i++) { sm[j["surgeons"][i]["id"]] = i; surgMax.push_back(j["surgeons"][i]["max_surgery_time"].get<vector<int>>()); }
    N = j["nurses"].size(); nmax.assign(N, vector<int>(S, -1)); working.assign(S, {});
    for (int i = 0; i < N; i++) {
      auto& jn = j["nurses"][i]; nurseId.push_back(jn["id"]); nskill.push_back(jn["skill_level"]);
      for (auto& ws : jn["working_shifts"]) {
        int sh = find(shiftNames.begin(), shiftNames.end(), ws["shift"].get<string>()) - shiftNames.begin();
        int s = (int)ws["day"] * SPD + sh; nmax[i][s] = ws["max_load"]; working[s].push_back(i);
      }
    }
    P = j["patients"].size(); O = j["occupants"].size(); E = P + O;
    auto addE = [&](json& p, bool isOcc) {
      gender.push_back(p["gender"] == "A" ? 0 : 1); age.push_back(agm[p["age_group"]]); los.push_back(p["length_of_stay"]);
      wl.push_back(p["workload_produced"].get<vector<int>>()); sk.push_back(p["skill_level_required"].get<vector<int>>());
      vector<char> c(R, 1);
      if (!isOcc) {
        mand.push_back(p["mandatory"].get<bool>()); rel.push_back(p["surgery_release_day"]);
        last.push_back(mand.back() ? (int)p["surgery_due_day"] : D - 1);
        dur.push_back(p["surgery_duration"]); surg.push_back(sm[p["surgeon_id"]]);
        if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
          for (auto& r : p["incompatible_room_ids"]) c[rm[r]] = 0;
        occRoom.push_back(-1);
      } else {
        mand.push_back(1); rel.push_back(0); last.push_back(0); dur.push_back(0); surg.push_back(-1);
        occRoom.push_back(rm[p["room_id"]]);
      }
      compat.push_back(c); vector<int> cl; for (int r = 0; r < R; r++) if (c[r]) cl.push_back(r); compatList.push_back(cl);
    };
    for (auto& p : j["patients"]) { patId.push_back(p["id"]); addE(p, false); }
    for (auto& p : j["occupants"]) { patId.push_back(p["id"]); addE(p, true); }
  }
};

static ll HW = 150;
static int PM = 65;

struct State {
  const Inst* I;
  vector<int> adm, room, ot;
  vector<vector<int>> rdCnt, rdA; // [r][d]
  vector<vector<array<int,8>>> rdAge;
  vector<vector<vector<int>>> rdList;
  vector<vector<int>> rsn; // [r][s]
  vector<vector<int>> nload; // [n][s]
  vector<vector<int>> otLoad, sLoad; // [t][d], [s][d]
  vector<vector<vector<int>>> sdt; vector<vector<int>> sdDist;
  vector<vector<short>> pn; vector<int> pdist;
  ll hard = 0; ll sc[8] = {0}; ll cost = 0;

  void init(const Inst& in) {
    I = &in;
    adm.assign(in.E, -1); room.assign(in.E, -1); ot.assign(in.E, -1);
    rdCnt.assign(in.R, vector<int>(in.D, 0)); rdA = rdCnt;
    rdAge.assign(in.R, vector<array<int,8>>(in.D)); for (auto& v : rdAge) for (auto& a : v) a.fill(0);
    rdList.assign(in.R, vector<vector<int>>(in.D));
    rsn.assign(in.R, vector<int>(in.S, -1));
    nload.assign(in.N, vector<int>(in.S, 0));
    otLoad.assign(in.T, vector<int>(in.D, 0)); sLoad.assign(in.NS, vector<int>(in.D, 0));
    sdt.assign(in.NS, vector<vector<int>>(in.D, vector<int>(in.T, 0))); sdDist.assign(in.NS, vector<int>(in.D, 0));
    pn.assign(in.E, vector<short>(in.N, 0)); pdist.assign(in.E, 0);
    hard = 0; for (auto& x : sc) x = 0;
    for (int p = 0; p < in.P; p++) { if (in.mand[p]) hard++; else sc[7]++; }
  }
  ll hw = 1000;
  inline ll total() const { ll c = hw * hard; for (int i = 0; i < 8; i++) c += I->w[i] * sc[i]; return c; }
  inline int ageCost(int r, int d) const {
    auto& a = rdAge[r][d]; int mn = -1, mx = -1;
    for (int g = 0; g < I->AG; g++) if (a[g]) { if (mn < 0) mn = g; mx = g; }
    return mn < 0 ? 0 : mx - mn;
  }
  inline int excess(int n, int s) const { int m = I->nmax[n][s]; return nload[n][s] > m ? nload[n][s] - m : 0; }
  inline int skc(int e, int idx, int n) const { int x = I->sk[e][idx] - I->nskill[n]; return x > 0 ? x : 0; }

  // sign=+1 add, -1 remove
  void place(int e, int d, int r, int t, int sign) {
    const Inst& in = *I;
    int L = in.los[e]; int de = min(in.D, d + L);
    for (int dd = d; dd < de; dd++) {
      int cnt = rdCnt[r][dd], a = rdA[r][dd];
      hard -= max(0, cnt - in.cap[r]) + min(a, cnt - a);
      sc[0] -= ageCost(r, dd);
      rdCnt[r][dd] += sign; if (in.gender[e] == 0) rdA[r][dd] += sign;
      rdAge[r][dd][in.age[e]] += sign;
      cnt = rdCnt[r][dd]; a = rdA[r][dd];
      hard += max(0, cnt - in.cap[r]) + min(a, cnt - a);
      sc[0] += ageCost(r, dd);
      auto& lst = rdList[r][dd];
      if (sign > 0) lst.push_back(e); else { for (size_t i = 0; i < lst.size(); i++) if (lst[i] == e) { lst[i] = lst.back(); lst.pop_back(); break; } }
      for (int k = 0; k < in.SPD; k++) {
        int s = dd * in.SPD + k; int idx = s - d * in.SPD; int n = rsn[r][s];
        if (n < 0) continue;
        sc[3] -= excess(n, s); nload[n][s] += sign * in.wl[e][idx]; sc[3] += excess(n, s);
        sc[1] += sign * skc(e, idx, n);
        if (sign > 0) { if (pn[e][n]++ == 0) { pdist[e]++; sc[2]++; } }
        else { if (--pn[e][n] == 0) { pdist[e]--; sc[2]--; } }
      }
    }
    if (e < in.P) {
      int sg = in.surg[e], du = in.dur[e];
      // OT
      int ol = otLoad[t][d];
      hard -= max(0, ol - in.otAvail[t][d]); sc[4] -= (ol > 0);
      ol += sign * du; otLoad[t][d] = ol;
      hard += max(0, ol - in.otAvail[t][d]); sc[4] += (ol > 0);
      int sl = sLoad[sg][d];
      hard -= max(0, sl - in.surgMax[sg][d]); sl += sign * du; sLoad[sg][d] = sl; hard += max(0, sl - in.surgMax[sg][d]);
      sc[5] -= max(0, sdDist[sg][d] - 1);
      if (sign > 0) { if (sdt[sg][d][t]++ == 0) sdDist[sg][d]++; } else { if (--sdt[sg][d][t] == 0) sdDist[sg][d]--; }
      sc[5] += max(0, sdDist[sg][d] - 1);
      sc[6] += sign * (d - in.rel[e]);
      if (in.mand[e]) hard -= sign; else sc[7] -= sign;
    }
    if (sign > 0) { adm[e] = d; room[e] = r; ot[e] = t; } else { adm[e] = -1; room[e] = -1; ot[e] = -1; }
  }
  void setNurse(int r, int s, int n2) {
    const Inst& in = *I;
    int n1 = rsn[r][s]; if (n1 == n2) return;
    int d = s / in.SPD; int W = 0;
    for (int e : rdList[r][d]) {
      int idx = s - adm[e] * in.SPD; W += in.wl[e][idx];
      if (n1 >= 0) { sc[1] -= skc(e, idx, n1); if (--pn[e][n1] == 0) { pdist[e]--; sc[2]--; } }
      sc[1] += skc(e, idx, n2); if (pn[e][n2]++ == 0) { pdist[e]++; sc[2]++; }
    }
    if (n1 >= 0) { sc[3] -= excess(n1, s); nload[n1][s] -= W; sc[3] += excess(n1, s); }
    sc[3] -= excess(n2, s); nload[n2][s] += W; sc[3] += excess(n2, s);
    rsn[r][s] = n2;
  }
};

struct Solver {
  const Inst& in; State st; mt19937_64 rng;
  vector<int> bestAdm, bestRoom, bestOt; vector<vector<int>> bestRsn; ll bestCost = LLONG_MAX; ll bestHard = 0;
  vector<vector<int>> bySurg;
  Solver(const Inst& i, uint64_t seed) : in(i), rng(seed) { bySurg.assign(in.NS, {}); for (int p = 0; p < in.P; p++) bySurg[in.surg[p]].push_back(p); }
  int rnd(int n) { return (int)(rng() % (uint64_t)n); }
  double rnd01() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }

  int pickOt(int p, int d) {
    int sg = in.surg[p];
    if (rnd(2) == 0 && st.sdDist[sg][d] > 0) {
      for (int k = 0; k < 3; k++) { int t = rnd(in.T); if (st.sdt[sg][d][t]) return t; }
    }
    if (rnd(2) == 0) { // open OT
      for (int k = 0; k < 4; k++) { int t = rnd(in.T); if (st.otLoad[t][d] > 0) return t; }
    }
    for (int k = 0; k < 10; k++) { int t = rnd(in.T); if (in.otAvail[t][d] > 0) return t; }
    return rnd(in.T);
  }
  ll myHW = 1000;
  void initial() {
    st.init(in); st.hw = 1000;
    // nurses: each room each shift a working nurse, try continuity: same nurse as prev shift-type day if working
    for (int r = 0; r < in.R; r++) for (int s = 0; s < in.S; s++) {
      auto& w = in.working[s]; if (w.empty()) continue;
      st.setNurse(r, s, w[rnd(w.size())]);
    }
    for (int o = in.P; o < in.E; o++) st.place(o, 0, in.occRoom[o], -1, +1);
    vector<int> order;
    for (int p = 0; p < in.P; p++) order.push_back(p);
    stable_sort(order.begin(), order.end(), [&](int a, int b) { if (in.mand[a] != in.mand[b]) return in.mand[a] > in.mand[b]; return in.last[a] - in.rel[a] < in.last[b] - in.rel[b]; });
    for (int p : order) {
      ll base = st.total(); ll bestD = LLONG_MAX; int bd = -1, br = -1, bt = -1;
      for (int d = in.rel[p]; d <= in.last[p]; d++) {
        for (int r : in.compatList[p]) {
          int t = -1; ll btd = LLONG_MAX;
          // choose ot greedily
          for (int tt = 0; tt < in.T; tt++) {
            if (in.otAvail[tt][d] <= 0) continue;
            st.place(p, d, r, tt, +1); ll dl = st.total() - base; st.place(p, d, r, tt, -1);
            if (dl < btd) { btd = dl; t = tt; }
          }
          if (t >= 0 && btd < bestD) { bestD = btd; bd = d; br = r; bt = t; }
        }
      }
      if (bd >= 0 && (in.mand[p] || bestD < 0)) st.place(p, bd, br, bt, +1);
    }
  }
  void loadState(const vector<int>& A, const vector<int>& Rm, const vector<int>& Ot, const vector<vector<int>>& Rsn) {
    st.init(in); st.hw = myHW;
    for (int r = 0; r < in.R; r++) for (int s = 0; s < in.S; s++) if (Rsn[r][s] >= 0) st.setNurse(r, s, Rsn[r][s]);
    for (int o = in.P; o < in.E; o++) st.place(o, 0, in.occRoom[o], -1, +1);
    for (int p = 0; p < in.P; p++) if (A[p] >= 0) st.place(p, A[p], Rm[p], Ot[p], +1);
  }
  void saveBest() {
    bestAdm = st.adm; bestRoom = st.room; bestOt = st.ot; bestRsn = st.rsn; bestCost = st.total(); bestHard = st.hard;
  }
  void run(double tEnd, double T0, double T1) {
    st.hw = myHW; bestCost = LLONG_MAX;
    ll cur = st.total(); saveBest(); if (st.hard > 0) bestCost = LLONG_MAX / 2;
    double tStart = elapsed(); double temp = T0; long it = 0;
    vector<int> sched, unsched;
    while (true) {
      if ((it & 1023) == 0) {
        double el = elapsed(); if (el >= tEnd) break;
        double fr = (el - tStart) / (tEnd - tStart);
        temp = T0 * pow(T1 / T0, fr);
      }
      it++;
      int mv = rnd(100);
      if (mv == 0 && rnd(2) == 0) { // close an OT-day: move its patients to other OTs
        int t = rnd(in.T), d = rnd(in.D); if (st.otLoad[t][d] == 0) continue;
        vector<array<int,2>> ch; // patient, new ot
        bool ok = true;
        for (int p = 0; p < in.P && ok; p++) if (st.adm[p] == d && st.ot[p] == t) {
          int sg = in.surg[p], t2 = -1;
          for (int k = 0; k < in.T; k++) if (k != t && st.sdt[sg][d][k] && rnd(2)) { t2 = k; break; }
          if (t2 < 0) for (int k = 0; k < 6; k++) { int c = rnd(in.T); if (c != t && st.otLoad[c][d] > 0) { t2 = c; break; } }
          if (t2 < 0) ok = false; else ch.push_back({p, t2});
        }
        if (!ok || ch.empty()) continue;
        for (auto& c : ch) { int p = c[0]; int rr = st.room[p]; st.place(p, d, rr, t, -1); st.place(p, d, rr, c[1], +1); }
        ll nc = st.total(); ll dl = nc - cur;
        if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc;
        else for (int i = (int)ch.size() - 1; i >= 0; i--) { int p = ch[i][0]; int rr = st.room[p]; st.place(p, d, rr, ch[i][1], -1); st.place(p, d, rr, t, +1); }
        if (cur < bestCost && st.hard == 0) saveBest();
        continue;
      }
      if (mv < PM) { // patient moves
        int p = rnd(in.P);
        int od = st.adm[p], orr = st.room[p], ot = st.ot[p];
        int kind = rnd(10);
        if (od < 0 && rnd(2) == 0) { // replace a same-surgeon patient q
          int q;
          if (rnd(2)) { auto& bl = bySurg[in.surg[p]]; q = bl[rnd(bl.size())]; }
          else {
            int d0 = in.rel[p] + rnd(in.last[p] - in.rel[p] + 1); int r0 = in.compatList[p][rnd(in.compatList[p].size())];
            auto& L = st.rdList[r0][d0]; if (L.empty()) continue; q = L[rnd(L.size())]; if (q >= in.P) continue;
          }
          if (q == p || st.adm[q] < 0) continue;
          int qd = st.adm[q], qr = st.room[q], qt = st.ot[q];
          int d = (qd >= in.rel[p] && qd <= in.last[p]) ? qd : in.rel[p] + rnd(in.last[p] - in.rel[p] + 1);
          int r = in.compat[p][qr] ? qr : in.compatList[p][rnd(in.compatList[p].size())];
          int t = d == qd ? qt : pickOt(p, d);
          bool drop = !in.mand[q] && rnd(2) == 0;
          int qd2 = -1, qr2 = -1, qt2 = -1;
          st.place(q, qd, qr, qt, -1);
          if (!drop) { qd2 = in.rel[q] + rnd(in.last[q] - in.rel[q] + 1); qr2 = in.compatList[q][rnd(in.compatList[q].size())]; qt2 = pickOt(q, qd2); st.place(q, qd2, qr2, qt2, +1); }
          st.place(p, d, r, t, +1);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc;
          else { st.place(p, d, r, t, -1); if (!drop) st.place(q, qd2, qr2, qt2, -1); st.place(q, qd, qr, qt, +1); }
        } else if (od < 0) {
          int d = in.rel[p] + rnd(in.last[p] - in.rel[p] + 1);
          int r = in.compatList[p][rnd(in.compatList[p].size())];
          int t = pickOt(p, d);
          st.place(p, d, r, t, +1);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc; else st.place(p, d, r, t, -1);
        } else if (kind == 0 && !in.mand[p]) {
          st.place(p, od, orr, ot, -1);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc; else st.place(p, od, orr, ot, +1);
        } else if (kind <= 5) {
          int d = od, r = orr, t = ot; int k2 = rnd(4);
          if (k2 == 0) { d = in.rel[p] + rnd(in.last[p] - in.rel[p] + 1); t = pickOt(p, d); }
          else if (k2 == 1) { r = in.compatList[p][rnd(in.compatList[p].size())]; }
          else if (k2 == 2) { t = pickOt(p, d); }
          else { int dd = d + (rnd(2) ? 1 : -1); if (dd < in.rel[p] || dd > in.last[p]) continue; d = dd; t = pickOt(p, d); }
          if (d == od && r == orr && t == ot) continue;
          st.place(p, od, orr, ot, -1); st.place(p, d, r, t, +1);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc; else { st.place(p, d, r, t, -1); st.place(p, od, orr, ot, +1); }
        } else { // swap with another scheduled patient: rooms or days
          int q = rnd(2) ? rnd(in.P) : bySurg[in.surg[p]][rnd(bySurg[in.surg[p]].size())];
          if (q == p || st.adm[q] < 0) continue;
          int qd = st.adm[q], qr = st.room[q], qt = st.ot[q];
          int pd2 = od, pr2 = orr, pt2 = ot, qd2 = qd, qr2 = qr, qt2 = qt;
          if (kind <= 7) { pr2 = qr; qr2 = orr; if (pr2 == qr2) continue; }
          else { pd2 = qd; qd2 = od; pt2 = qt; qt2 = ot; pr2 = qr; qr2 = orr; if (pd2 == qd2) continue; }
          if (!in.compat[p][pr2] || !in.compat[q][qr2]) continue;
          if (pd2 < in.rel[p] || pd2 > in.last[p] || qd2 < in.rel[q] || qd2 > in.last[q]) continue;
          if (in.otAvail[pt2][pd2] <= 0 || in.otAvail[qt2][qd2] <= 0) continue;
          st.place(p, od, orr, ot, -1); st.place(q, qd, qr, qt, -1);
          st.place(p, pd2, pr2, pt2, +1); st.place(q, qd2, qr2, qt2, +1);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc;
          else { st.place(p, pd2, pr2, pt2, -1); st.place(q, qd2, qr2, qt2, -1); st.place(p, od, orr, ot, +1); st.place(q, qd, qr, qt, +1); }
        }
      } else { // nurse moves
        if (rnd(4) == 0) { // patient-centric continuity move
          int e = rnd(in.E); if (st.adm[e] < 0) continue;
          int a = st.adm[e], r = st.room[e]; int len = min(in.D, a + in.los[e]) * in.SPD - a * in.SPD;
          int s = a * in.SPD + rnd(len), s2 = a * in.SPD + rnd(len);
          int n2 = st.rsn[r][s2], n1 = st.rsn[r][s]; if (n1 == n2 || in.nmax[n2][s] < 0) continue;
          st.setNurse(r, s, n2);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc; else st.setNurse(r, s, n1);
          if (cur < bestCost && st.hard == 0) saveBest();
          continue;
        }
        int r = rnd(in.R), s = rnd(in.S);
        if (st.rdCnt[r][s / in.SPD] == 0) continue;
        auto& w = in.working[s]; if (w.size() < 2) continue;
        int k = rnd(10);
        int n1 = st.rsn[r][s];
        if (k < 4) {
          int n2;
          if (k < 2) { // copy from neighbor shift of same room
            int s2 = s + (rnd(2) ? 1 : -1) * (rnd(2) ? 1 : in.SPD);
            if (s2 < 0 || s2 >= in.S) continue;
            n2 = st.rsn[r][s2]; if (in.nmax[n2][s] < 0) continue;
          } else n2 = w[rnd(w.size())];
          if (n2 == n1) continue;
          st.setNurse(r, s, n2);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc; else st.setNurse(r, s, n1);
        } else if (k < 7) { // swap with another room same shift
          int r2 = rnd(in.R); int n2 = st.rsn[r2][s]; if (n2 == n1) continue;
          st.setNurse(r, s, n2); st.setNurse(r2, s, n1);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc; else { st.setNurse(r2, s, n2); st.setNurse(r, s, n1); }
        } else { // block: assign nurse n2 to room r for a run of shifts where n2 works
          int n2 = w[rnd(w.size())]; if (n2 == n1) continue;
          int len = 2 + rnd(6);
          vector<pair<int,int>> ch; ch.push_back({s, n1});
          int s2 = s;
          for (int i = 1; i < len; i++) { s2++; if (s2 >= in.S || in.nmax[n2][s2] < 0) break; ch.push_back({s2, st.rsn[r][s2]}); }
          for (auto& c : ch) st.setNurse(r, c.first, n2);
          ll nc = st.total(); ll dl = nc - cur;
          if (dl <= 0 || rnd01() < exp(-dl / temp)) cur = nc; else { for (int i = ch.size() - 1; i >= 0; i--) st.setNurse(r, ch[i].first, ch[i].second); }
        }
      }
      if (cur < bestCost && st.hard == 0) saveBest();
      if ((it & 65535) == 0 && sync) {
        double el = elapsed(); double fr = (el - tStart) / (tEnd - tStart);
        if (fr > nextSync) {
          nextSync += syncStep;
          lock_guard<mutex> lk(gmu);
          if (bestCost < gBest->bestCost) { gBest->bestCost = bestCost; gBest->bestAdm = bestAdm; gBest->bestRoom = bestRoom; gBest->bestOt = bestOt; gBest->bestRsn = bestRsn; gBest->bestHard = bestHard; }
          else if (gBest->bestCost < bestCost && rnd(2) == 0) {
            loadState(gBest->bestAdm, gBest->bestRoom, gBest->bestOt, gBest->bestRsn); cur = st.total(); saveBest();
          }
        }
      }
    }
    iters = it;
  }
  long iters = 0;
  bool sync = false; double nextSync = 0.3, syncStep = 0.1;
  static mutex gmu; static Solver* gBest;
};
mutex Solver::gmu; Solver* Solver::gBest = nullptr;

void writeSol(const Inst& in, const Solver& s, const string& fn) {
  json out; out["patients"] = json::array();
  for (int p = 0; p < in.P; p++) {
    json jp; jp["id"] = in.patId[p];
    if (s.bestAdm[p] < 0) jp["admission_day"] = "none";
    else { jp["admission_day"] = s.bestAdm[p]; jp["room"] = in.roomId[s.bestRoom[p]]; jp["operating_theater"] = in.otId[s.bestOt[p]]; }
    out["patients"].push_back(jp);
  }
  out["nurses"] = json::array();
  for (int n = 0; n < in.N; n++) {
    json jn; jn["id"] = in.nurseId[n]; jn["assignments"] = json::array();
    for (int sh = 0; sh < in.S; sh++) {
      if (in.nmax[n][sh] < 0) continue;
      json a; a["day"] = sh / in.SPD; a["shift"] = in.shiftNames[sh % in.SPD]; a["rooms"] = json::array();
      for (int r = 0; r < in.R; r++) if (s.bestRsn[r][sh] == n) a["rooms"].push_back(in.roomId[r]);
      jn["assignments"].push_back(a);
    }
    out["nurses"].push_back(jn);
  }
  string tmp = fn + ".tmp";
  { ofstream f(tmp); f << out.dump(1); }
  rename(tmp.c_str(), fn.c_str());
}

int main(int argc, char** argv) {
  T_START = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  string instF = argv[1], solF = argv[2]; double tl = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  Inst in; in.load(instF);
  double tEnd = tl * 0.97 - 1.0; if (tEnd < tl * 0.5) tEnd = tl * 0.8;
  if (getenv("HW")) HW = atoll(getenv("HW"));
  if (getenv("PM")) PM = atoi(getenv("PM"));
  int NT = getenv("NT") ? atoi(getenv("NT")) : 4;
  double T0 = getenv("T0") ? atof(getenv("T0")) : 100.0, T1 = getenv("T1") ? atof(getenv("T1")) : 0.3;
  vector<unique_ptr<Solver>> sv;
  for (int i = 0; i < NT; i++) sv.emplace_back(new Solver(in, seed * 1000003ULL + i * 7919ULL + 1));
  Solver gb(in, 0); gb.bestCost = LLONG_MAX; Solver::gBest = &gb;
  bool doSync = getenv("SYNC") ? atoi(getenv("SYNC")) : 1;
  for (auto& x : sv) x->sync = doSync;
  for (int i = 0; i < NT; i++) sv[i]->myHW = (i == 3) ? 1000 : HW;
  vector<thread> th;
  for (int i = 0; i < NT; i++) th.emplace_back([&, i]() { sv[i]->initial(); sv[i]->run(tEnd, T0, T1); });
  for (auto& t : th) t.join();
  int bi = 0;
  for (int i = 0; i < NT; i++) {
    fprintf(stderr, "thread %d: best %lld hard %lld iters %ld\n", i, sv[i]->bestCost, sv[i]->bestHard, sv[i]->iters);
    if (sv[i]->bestCost < sv[bi]->bestCost) bi = i;
  }
  writeSol(in, *sv[bi], solF);
  fprintf(stderr, "time %.1f best %lld\n", elapsed(), sv[bi]->bestCost);
  return 0;
}
