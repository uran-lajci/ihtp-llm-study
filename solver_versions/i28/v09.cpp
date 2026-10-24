#include <bits/stdc++.h>
#include "json.hpp"
#include <barrier>
using namespace std;
using json = nlohmann::json;

static const long long WR = 5000, WMAND = 5000;
struct Inst {
  int D, S, SL, A, P, O, NP, R, T, N, SG;
  int wAge, wSk, wCont, wWl, wOpen, wTr, wDel, wUns;
  vector<string> shiftNames, roomId, otId, nurseId, pid;
  vector<int> cap, nskill;
  vector<vector<int>> nmax;  // n x S, -1 not working
  vector<vector<int>> working; // s -> nurses
  vector<vector<int>> otAvail, sgMax;
  // persons
  vector<int> gender, age, los, surgeon, dur, rel, last, mand, fixRoom;
  vector<vector<int>> wl, sk;
  vector<vector<char>> incompat;
  vector<vector<int>> compRooms;
};
Inst I;

void load(const string& fn) {
  ifstream is(fn); json j; is >> j;
  I.D = j["days"]; I.SL = j["skill_levels"];
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  I.S = I.D * 3;
  vector<string> ages; for (auto& a : j["age_groups"]) ages.push_back(a);
  I.A = ages.size();
  auto& w = j["weights"];
  I.wAge = w["room_mixed_age"]; I.wSk = w["room_nurse_skill"]; I.wCont = w["continuity_of_care"];
  I.wWl = w["nurse_eccessive_workload"]; I.wOpen = w["open_operating_theater"]; I.wTr = w["surgeon_transfer"];
  I.wDel = w["patient_delay"]; I.wUns = w["unscheduled_optional"];
  map<string,int> rmap, smap, tmap;
  for (auto& r : j["rooms"]) { rmap[r["id"]] = I.roomId.size(); I.roomId.push_back(r["id"]); I.cap.push_back(r["capacity"]); }
  I.R = I.roomId.size();
  for (auto& t : j["operating_theaters"]) { tmap[t["id"]] = I.otId.size(); I.otId.push_back(t["id"]); vector<int> a; for (auto& x : t["availability"]) a.push_back(x); I.otAvail.push_back(a); }
  I.T = I.otId.size();
  for (auto& s : j["surgeons"]) { smap[s["id"]] = I.sgMax.size(); vector<int> a; for (auto& x : s["max_surgery_time"]) a.push_back(x); I.sgMax.push_back(a); }
  I.SG = I.sgMax.size();
  auto ageIdx = [&](const string& s) { for (int i = 0; i < I.A; i++) if (ages[i] == s) return i; return 0; };
  auto shIdx = [&](const string& s) { for (int i = 0; i < 3; i++) if (I.shiftNames[i] == s) return i; return 0; };
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.NP = I.P + I.O;
  int NP = I.NP;
  I.gender.resize(NP); I.age.resize(NP); I.los.resize(NP); I.surgeon.assign(NP,-1); I.dur.assign(NP,0);
  I.rel.assign(NP,0); I.last.assign(NP,0); I.mand.assign(NP,1); I.fixRoom.assign(NP,-1); I.wl.resize(NP); I.sk.resize(NP);
  I.incompat.assign(NP, vector<char>(I.R, 0)); I.compRooms.resize(NP);
  for (int i = 0; i < NP; i++) {
    bool occ = i >= I.P;
    auto& p = occ ? j["occupants"][i - I.P] : j["patients"][i];
    if (!occ) I.pid.push_back(p["id"]); else I.pid.push_back(p["id"]);
    I.gender[i] = p["gender"] == "A" ? 0 : 1;
    I.age[i] = ageIdx(p["age_group"]);
    I.los[i] = p["length_of_stay"];
    for (auto& x : p["workload_produced"]) I.wl[i].push_back(x);
    for (auto& x : p["skill_level_required"]) I.sk[i].push_back(x);
    if (occ) { I.fixRoom[i] = rmap[p["room_id"]]; I.rel[i] = I.last[i] = 0; }
    else {
      I.mand[i] = p["mandatory"];
      I.rel[i] = p["surgery_release_day"];
      I.last[i] = I.mand[i] ? (int)p["surgery_due_day"] : I.D - 1;
      if (I.last[i] > I.D - 1) I.last[i] = I.D - 1;
      I.dur[i] = p["surgery_duration"];
      I.surgeon[i] = smap[p["surgeon_id"]];
      if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
        for (auto& r : p["incompatible_room_ids"]) I.incompat[i][rmap[r]] = 1;
    }
    for (int r = 0; r < I.R; r++) if (!I.incompat[i][r]) I.compRooms[i].push_back(r);
  }
  I.N = j["nurses"].size();
  I.nmax.assign(I.N, vector<int>(I.S, -1)); I.working.resize(I.S);
  for (int n = 0; n < I.N; n++) {
    auto& nu = j["nurses"][n];
    I.nurseId.push_back(nu["id"]); I.nskill.push_back(nu["skill_level"]);
    for (auto& ws : nu["working_shifts"]) {
      int s = (int)ws["day"] * 3 + shIdx(ws["shift"]);
      I.nmax[n][s] = ws["max_load"];
      I.working[s].push_back(n);
    }
  }
}

struct Sol { vector<int> adm, room, ot; vector<vector<int>> rsn; long long cost = LLONG_MAX; };

struct State {
  mt19937_64 rng;
  vector<int> adm, room, ot;
  vector<vector<int>> rdCnt; vector<vector<array<int,2>>> rdG; vector<vector<vector<int>>> rdAge;
  vector<vector<vector<int>>> rdList;
  vector<vector<int>> rsn, rsLoad; vector<vector<vector<int>>> rsSk;
  vector<vector<int>> nsLoad;
  vector<vector<short>> pn; vector<int> pdist;
  vector<vector<int>> otLoad, otCnt, sgLoad; vector<vector<vector<int>>> sgot;
  long long soft = 0, hard = 0, hM = 0, WM = 1000;
  bool hardOnly = false;
  long long total() const { if (hardOnly) return hard * 10; return soft + WR * (hard - hM) + WM * hM; }
  long long ah, as, am;
  int rnd(int n) { return (int)(rng() % (uint64_t)n); }
  double U() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }

  void init(uint64_t seed) {
    rng.seed(seed);
    int D = I.D, S = I.S, R = I.R;
    adm.assign(I.NP, -1); room.assign(I.NP, -1); ot.assign(I.NP, -1);
    rdCnt.assign(R, vector<int>(D, 0)); rdG.assign(R, vector<array<int,2>>(D, {0,0}));
    rdAge.assign(R, vector<vector<int>>(D, vector<int>(I.A, 0)));
    rdList.assign(R, vector<vector<int>>(D));
    rsn.assign(R, vector<int>(S, -1)); rsLoad.assign(R, vector<int>(S, 0));
    rsSk.assign(R, vector<vector<int>>(S, vector<int>(I.SL, 0)));
    nsLoad.assign(I.N, vector<int>(S, 0));
    pn.assign(I.NP, vector<short>(I.N, 0)); pdist.assign(I.NP, 0);
    otLoad.assign(I.T, vector<int>(D, 0)); otCnt.assign(I.T, vector<int>(D, 0));
    sgLoad.assign(I.SG, vector<int>(D, 0)); sgot.assign(I.SG, vector<vector<int>>(D, vector<int>(I.T, 0)));
    soft = hard = hM = 0;
    for (int r = 0; r < R; r++) for (int s = 0; s < S; s++) {
      if (I.working[s].empty()) { fprintf(stderr, "no nurse in shift %d\n", s); continue; }
      rsn[r][s] = I.working[s][rnd(I.working[s].size())];
    }
    // all unscheduled cost
    for (int p = 0; p < I.P; p++) { if (I.mand[p]) { hard++; } else soft += I.wUns; }
    for (int p = I.P; p < I.NP; p++) addP(p, 0, I.fixRoom[p], -1);
  }
  inline void rdCost(int r, int d, int sg) {
    int c = rdCnt[r][d]; if (!c) return;
    long long h = max(0, c - I.cap[r]) + min(rdG[r][d][0], rdG[r][d][1]);
    int mn = -1, mx = -1; auto& a = rdAge[r][d];
    for (int g = 0; g < I.A; g++) if (a[g]) { if (mn < 0) mn = g; mx = g; }
    ah += sg * h; as += sg * (long long)I.wAge * (mx - mn);
  }
  inline long long nsCost(int n, int s) { return (long long)I.wWl * max(0, nsLoad[n][s] - I.nmax[n][s]); }
  inline void otCost(int t, int d, int sg) { int h = max(0, otLoad[t][d] - I.otAvail[t][d]); ah += sg * h; am += sg * h; as += sg * (otCnt[t][d] > 0 ? I.wOpen : 0); }
  inline void sgCost(int g, int d, int sg) {
    int k = 0; for (int t = 0; t < I.T; t++) if (sgot[g][d][t]) k++;
    int h = max(0, sgLoad[g][d] - I.sgMax[g][d]); ah += sg * h; am += sg * h;
    as += sg * (k > 1 ? (long long)I.wTr * (k - 1) : 0);
  }
  // sign=+1 add, -1 remove
  void apply(int p, int d, int r, int t, int sg) {
    long long dc = 0; ah = as = am = 0;
    int e = min(d + I.los[p], I.D);
    int g = I.gender[p], ag = I.age[p];
    for (int dd = d; dd < e; dd++) {
      rdCost(r, dd, -1);
      rdCnt[r][dd] += sg; rdG[r][dd][g] += sg; rdAge[r][dd][ag] += sg;
      if (sg > 0) rdList[r][dd].push_back(p);
      else { auto& L = rdList[r][dd]; for (size_t i = 0; i < L.size(); i++) if (L[i] == p) { L[i] = L.back(); L.pop_back(); break; } }
      rdCost(r, dd, 1);
      for (int sh = 0; sh < 3; sh++) {
        int s = dd * 3 + sh, k = (dd - d) * 3 + sh;
        if (p >= I.P) k = s;
        int w = I.wl[p][k], l = I.sk[p][k], n = rsn[r][s];
        rsLoad[r][s] += sg * w; rsSk[r][s][l] += sg;
        if (n < 0) continue;
        dc -= nsCost(n, s); nsLoad[n][s] += sg * w; dc += nsCost(n, s);
        if (l > I.nskill[n]) dc += sg * (long long)I.wSk * (l - I.nskill[n]);
        if (sg > 0) { if (pn[p][n]++ == 0) { pdist[p]++; dc += I.wCont; } }
        else { if (--pn[p][n] == 0) { pdist[p]--; dc -= I.wCont; } }
      }
    }
    if (p < I.P) {
      int su = I.surgeon[p];
      otCost(t, d, -1); sgCost(su, d, -1);
      otLoad[t][d] += sg * I.dur[p]; otCnt[t][d] += sg; sgLoad[su][d] += sg * I.dur[p]; sgot[su][d][t] += sg;
      otCost(t, d, 1); sgCost(su, d, 1);
      dc += sg * (long long)I.wDel * (d - I.rel[p]);
      if (I.mand[p]) { ah -= sg; } else dc -= sg * (long long)I.wUns;
    }
    soft += dc + as; hard += ah; hM += am;
  }
  void addP(int p, int d, int r, int t) { adm[p] = d; room[p] = r; ot[p] = t; apply(p, d, r, t, +1); }
  void remP(int p) { if (adm[p] < 0) return; apply(p, adm[p], room[p], ot[p], -1); adm[p] = -1; room[p] = -1; ot[p] = -1; }
  void setNurse(int r, int s, int n2) {
    int n1 = rsn[r][s]; if (n1 == n2) return;
    long long dc = 0; int L = rsLoad[r][s];
    if (n1 >= 0) { dc -= nsCost(n1, s); nsLoad[n1][s] -= L; dc += nsCost(n1, s); }
    dc -= nsCost(n2, s); nsLoad[n2][s] += L; dc += nsCost(n2, s);
    auto& c = rsSk[r][s];
    for (int l = 0; l < I.SL; l++) if (c[l]) {
      if (n1 >= 0 && l > I.nskill[n1]) dc -= (long long)I.wSk * c[l] * (l - I.nskill[n1]);
      if (l > I.nskill[n2]) dc += (long long)I.wSk * c[l] * (l - I.nskill[n2]);
    }
    for (int q : rdList[r][s / 3]) {
      if (n1 >= 0 && --pn[q][n1] == 0) { pdist[q]--; dc -= I.wCont; }
      if (pn[q][n2]++ == 0) { pdist[q]++; dc += I.wCont; }
    }
    rsn[r][s] = n2;
    soft += dc;
  }
  void save(Sol& b) { b.adm = adm; b.room = room; b.ot = ot; b.rsn = rsn; b.cost = soft; }
};

std::barrier<>* gBar = nullptr; std::mutex gMx; Sol gBest;
const double CKF[] = {0.3, 0.4, 0.5, 0.6, 0.7, 0.75, 0.8, 0.85, 0.9, 0.95}; const int NCK = 10;
void loadSol(State& st, const Sol& b) {
  for (int p = 0; p < I.P; p++) st.remP(p);
  for (int p = 0; p < I.P; p++) if (b.adm[p] >= 0) st.addP(p, b.adm[p], b.room[p], b.ot[p]);
  for (int r = 0; r < I.R; r++) for (int s = 0; s < I.S; s++) if (b.rsn[r][s] >= 0) st.setNurse(r, s, b.rsn[r][s]);
}
void syncPoint(State& st, Sol& best) {
  { lock_guard<mutex> lk(gMx); if (!best.adm.empty() && best.cost < gBest.cost) gBest = best; }
  gBar->arrive_and_wait();
  if (!gBest.adm.empty() && gBest.cost < best.cost) { loadSol(st, gBest); best = gBest; }
  gBar->arrive_and_wait();
}
Sol runSA(uint64_t seed, double tlim, chrono::steady_clock::time_point t0, long long& iters) {
  State st; st.init(seed);
  auto elapsed = [&]() { return chrono::duration<double>(chrono::steady_clock::now() - t0).count(); };
  vector<pair<int,int>> undo; undo.reserve(64);
  vector<array<int,4>> chg; vector<int> cand;
  vector<vector<int>> sgPat(I.SG); for (int p = 0; p < I.P; p++) sgPat[I.surgeon[p]].push_back(p);
  Sol best;
  iters = 0;
  auto greedy = [&](bool mandOnly) {
    vector<int> order; for (int p = 0; p < I.P; p++) if (st.adm[p] < 0 && (!mandOnly || I.mand[p])) order.push_back(p);
    shuffle(order.begin(), order.end(), st.rng);
    stable_sort(order.begin(), order.end(), [&](int a, int b) { if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b]; if (I.mand[a]) return I.last[a] - I.rel[a] < I.last[b] - I.rel[b]; return false; });
    for (int p : order) {
      long long h0 = st.hard;
      long long base = st.total(); long long bestc = I.mand[p] ? LLONG_MAX : 0; int bd = -1, br = -1, bt = -1;
      for (int d = I.rel[p]; d <= I.last[p]; d++) for (int r : I.compRooms[p]) for (int t = 0; t < I.T; t++) {
        st.addP(p, d, r, t); long long dlt = st.total() - base; bool hok = st.hard <= h0 || I.mand[p]; st.remP(p);
        if (hok && (dlt < bestc || (dlt == bestc && st.rnd(3) == 0))) { bestc = dlt; bd = d; br = r; bt = t; }
      }
      if (bd >= 0) st.addP(p, bd, br, bt);
    }
  };
  bool phase1 = true;
  st.hardOnly = true;
  greedy(true);
  fprintf(stderr, "greedy mand hard %lld\n", st.hard);
  double Temp = 1, T0 = 30, T1 = 0.3, tstart = 0, tend = tlim;
  int ckI = 0;
  vector<char> canS(I.P); for (int p = 0; p < I.P; p++) canS[p] = I.rel[p] <= I.last[p] && !I.compRooms[p].empty();
  auto sa = [&]() {
  while (true) {
    if ((iters & 255) == 0) {
      double el = elapsed();
      if (!phase1) while (ckI < NCK && el >= CKF[ckI] * tlim) { syncPoint(st, best); ckI++; }
      if (el >= tend) break;
      if (phase1 && st.hard == 0) break;
      double frac = (el - tstart) / max(1e-9, tend - tstart);
      Temp = T0 * pow(T1 / T0, frac);
      if (false) { if (st.hM > 0) st.WM = min<long long>(2000, st.WM * 6 / 5 + 1); else st.WM = max<long long>(4, st.WM * 9 / 10); }
    }
    iters++;
    long long before = st.total();
    int mv = st.rnd(100);
    if (mv < 40) {
      int p = st.rnd(I.P);
      if ((phase1 && !I.mand[p]) || !canS[p]) continue;
      int od = st.adm[p], orr = st.room[p], ot = st.ot[p];
      int nd, nr, nt;
      if (od >= 0 && !I.mand[p] && st.rnd(20) == 0) {
        st.remP(p);
        long long dlt = st.total() - before;
        if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else st.addP(p, od, orr, ot);
      } else {
        int k = st.rnd(4);
        nd = (od < 0 || k == 0 || k == 3) ? I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1) : od;
        nr = (od < 0 || k == 1 || k == 3) ? I.compRooms[p][st.rnd(I.compRooms[p].size())] : orr;
        nt = (od < 0 || k == 2 || k == 3) ? st.rnd(I.T) : ot;
        if (od < 0 && st.rnd(2)) {
          // pick a currently-open theater on that day with a slight preference
        }
        if (nd == od && nr == orr && nt == ot) continue;
        st.remP(p); st.addP(p, nd, nr, nt);
        long long dlt = st.total() - before;
        if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else { st.remP(p); if (od >= 0) st.addP(p, od, orr, ot); }
      }
    } else if (mv < 48) {
      int p = st.rnd(I.P);
      if ((phase1 && !I.mand[p]) || !canS[p]) continue;
      int nd = I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1);
      int nr = (st.adm[p] >= 0 && st.rnd(2)) ? st.room[p] : I.compRooms[p][st.rnd(I.compRooms[p].size())];
      int nt = (st.adm[p] >= 0 && st.rnd(2)) ? st.ot[p] : st.rnd(I.T);
      if (nd == st.adm[p]) continue;
      chg.clear();
      auto mvp = [&](int q, int d, int r, int t) { chg.push_back({q, st.adm[q], st.room[q], st.ot[q]}); st.remP(q); if (d >= 0) st.addP(q, d, r, t); };
      mvp(p, nd, nr, nt);
      int g = I.surgeon[p];
      for (int it = 0; it < 6 && st.sgLoad[g][nd] > I.sgMax[g][nd]; it++) {
        cand.clear();
        for (int q : sgPat[g]) if (q != p && st.adm[q] == nd) cand.push_back(q);
        if (cand.empty()) break;
        int q = cand[st.rnd(cand.size())];
        if (!I.mand[q] && st.rnd(2)) mvp(q, -1, -1, -1);
        else { int d2 = I.rel[q] + st.rnd(I.last[q] - I.rel[q] + 1); if (d2 == nd) continue; mvp(q, d2, st.room[q], st.ot[q]); }
      }
      for (int it = 0; it < 6 && st.otLoad[nt][nd] > I.otAvail[nt][nd]; it++) {
        cand.clear();
        for (int q = 0; q < I.P; q++) if (q != p && st.adm[q] == nd && st.ot[q] == nt) cand.push_back(q);
        if (cand.empty()) break;
        int q = cand[st.rnd(cand.size())];
        int t2 = st.rnd(I.T); if (t2 == nt) continue;
        mvp(q, nd, st.room[q], t2);
      }
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else {
        for (int i = (int)chg.size() - 1; i >= 0; i--) { auto& c = chg[i]; st.remP(c[0]); if (c[1] >= 0) st.addP(c[0], c[1], c[2], c[3]); }
      }
    } else if (mv < 53) {
      // swap days of two patients of same surgeon
      int p = st.rnd(I.P); if (st.adm[p] < 0) continue;
      auto& L = sgPat[I.surgeon[p]]; int q = L[st.rnd(L.size())];
      if (q == p || st.adm[q] < 0 || st.adm[q] == st.adm[p]) continue;
      int dp = st.adm[p], dq = st.adm[q], tp = st.ot[p], tq = st.ot[q], rp = st.room[p], rq = st.room[q];
      if (dq < I.rel[p] || dq > I.last[p] || dp < I.rel[q] || dp > I.last[q]) continue;
      bool sw = st.rnd(2) && !I.incompat[p][rq] && !I.incompat[q][rp];
      st.remP(p); st.remP(q);
      st.addP(p, dq, sw ? rq : rp, tq); st.addP(q, dp, sw ? rp : rq, tp);
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else { st.remP(p); st.remP(q); st.addP(p, dp, rp, tp); st.addP(q, dq, rq, tq); }
    } else if (mv < 58) {
      // swap rooms of two scheduled patients
      int p = st.rnd(I.P), q = st.rnd(I.P);
      if (p == q || st.adm[p] < 0 || st.adm[q] < 0) continue;
      int rp = st.room[p], rq = st.room[q];
      if (rp == rq || I.incompat[p][rq] || I.incompat[q][rp]) continue;
      int dp = st.adm[p], dq = st.adm[q], tp = st.ot[p], tq = st.ot[q];
      bool swapDay = st.rnd(3) == 0 && dq >= I.rel[p] && dq <= I.last[p] && dp >= I.rel[q] && dp <= I.last[q];
      st.remP(p); st.remP(q);
      if (swapDay) { st.addP(p, dq, rq, tq); st.addP(q, dp, rp, tp); }
      else { st.addP(p, dp, rq, tp); st.addP(q, dq, rp, tq); }
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else { st.remP(p); st.remP(q); st.addP(p, dp, rp, tp); st.addP(q, dq, rq, tq); }
    } else if (mv < 61) {
      // replace: unscheduled optional p takes slot of scheduled q (same surgeon)
      int p = st.rnd(I.P); if (st.adm[p] >= 0 || I.mand[p] || phase1 || !canS[p]) continue;
      auto& L = sgPat[I.surgeon[p]]; int q = L[st.rnd(L.size())];
      if (st.adm[q] < 0 || I.mand[q]) continue;
      int dq = st.adm[q], rq = st.room[q], tq = st.ot[q];
      if (dq < I.rel[p] || dq > I.last[p]) continue;
      int nr = I.incompat[p][rq] ? I.compRooms[p][st.rnd(I.compRooms[p].size())] : rq;
      st.remP(q); st.addP(p, dq, nr, tq);
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else { st.remP(p); st.addP(q, dq, rq, tq); }
    } else if (mv < 64) {
      // targeted continuity: give patient p's shift a nurse already caring for p
      int p = st.rnd(I.NP); if (st.adm[p] < 0) continue;
      int d0 = st.adm[p], e = min(d0 + I.los[p], I.D), r = st.room[p];
      int s = d0 * 3 + st.rnd((e - d0) * 3);
      int s2 = d0 * 3 + st.rnd((e - d0) * 3);
      int n1 = st.rsn[r][s], n2 = st.rsn[r][s2];
      if (n1 < 0 || n2 < 0 || n1 == n2 || I.nmax[n2][s] < 0) continue;
      st.setNurse(r, s, n2);
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else st.setNurse(r, s, n1);
    } else if (mv < 70) {
      int r = st.rnd(I.R), s = st.rnd(I.S);
      if (st.rdCnt[r][s / 3] == 0 || I.working[s].size() < 2) continue;
      int n1 = st.rsn[r][s];
      int n2 = I.working[s][st.rnd(I.working[s].size())];
      if (n1 == n2) continue;
      st.setNurse(r, s, n2);
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else st.setNurse(r, s, n1);
    } else if (mv < 82) {
      // swap nurses between two rooms in a shift
      int s = st.rnd(I.S); int r1 = st.rnd(I.R), r2 = st.rnd(I.R);
      if (r1 == r2) continue;
      int n1 = st.rsn[r1][s], n2 = st.rsn[r2][s];
      if (n1 == n2 || n1 < 0 || n2 < 0) continue;
      if (st.rdCnt[r1][s / 3] == 0 && st.rdCnt[r2][s / 3] == 0) continue;
      st.setNurse(r1, s, n2); st.setNurse(r2, s, n1);
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else { st.setNurse(r1, s, n1); st.setNurse(r2, s, n2); }
    } else {
      // block assign a nurse to a room over consecutive shifts
      int r = st.rnd(I.R), s0 = st.rnd(I.S);
      if (st.rdCnt[r][s0 / 3] == 0 || I.working[s0].empty()) continue;
      int n = I.working[s0][st.rnd(I.working[s0].size())];
      int len = 2 + st.rnd(18);
      int dir = st.rnd(2) ? 1 : -1;
      undo.clear();
      for (int i = 0, s = s0; i < len && s >= 0 && s < I.S; i++, s += dir) {
        if (I.nmax[n][s] < 0) continue;
        if (st.rsn[r][s] == n) continue;
        undo.push_back({s, st.rsn[r][s]});
        st.setNurse(r, s, n);
      }
      if (undo.empty()) continue;
      long long dlt = st.total() - before;
      if (dlt <= 0 || st.U() < exp(-dlt / Temp)) {} else { for (int i = (int)undo.size() - 1; i >= 0; i--) st.setNurse(r, undo[i].first, undo[i].second); }
    }
    if (!phase1 && st.hard == 0 && st.soft < best.cost) st.save(best);
  }
  };
  for (int rep = 0; rep < 1000 && st.hard > 0; rep++) {
    tstart = elapsed(); if (tstart > 0.5 * tlim && rep > 0) break;
    tend = min(tlim, tstart + min(8.0, 0.3 * (tlim - tstart))); T0 = 30; T1 = 1;
    sa();
  }
  fprintf(stderr, "phase1 hard %lld at %.1fs\n", st.hard, elapsed());
  phase1 = false; st.hardOnly = false;
  greedy(false);
  fprintf(stderr, "greedy hard %lld soft %lld\n", st.hard, st.soft);
  if (st.hard == 0) st.save(best);
  tstart = elapsed(); tend = tlim; T0 = getenv("T0") ? atof(getenv("T0")) : 200; T1 = getenv("T1") ? atof(getenv("T1")) : 0.5;
  sa();
  while (ckI < NCK) { syncPoint(st, best); ckI++; }
  fprintf(stderr,"final hard %lld soft %lld\n", st.hard, st.soft);
  if (best.adm.empty()) { st.save(best); best.cost = LLONG_MAX/2; }
  return best;
}

void writeSol(const Sol& b, const string& fn) {
  json out; out["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json jp; jp["id"] = I.pid[p];
    if (b.adm[p] < 0) jp["admission_day"] = "none";
    else { jp["admission_day"] = b.adm[p]; jp["room"] = I.roomId[b.room[p]]; jp["operating_theater"] = I.otId[b.ot[p]]; }
    out["patients"].push_back(jp);
  }
  out["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json jn; jn["id"] = I.nurseId[n]; jn["assignments"] = json::array();
    for (int s = 0; s < I.S; s++) if (I.nmax[n][s] >= 0) {
      json a; a["day"] = s / 3; a["shift"] = I.shiftNames[s % 3]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (b.rsn[r][s] == n) a["rooms"].push_back(I.roomId[r]);
      jn["assignments"].push_back(a);
    }
    out["nurses"].push_back(jn);
  }
  ofstream os(fn); os << out.dump(1) << endl;
}

int main(int argc, char** argv) {
  auto t0 = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  load(argv[1]);
  double tl = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  double tlim = max(0.5, min(tl * 0.985, tl - 2.0));
  const int NT = 4;
  vector<Sol> res(NT); vector<long long> its(NT);
  vector<thread> th; std::barrier<> bar(NT); gBar = &bar;
  for (int i = 0; i < NT; i++) th.emplace_back([&, i]() { res[i] = runSA(seed * 1000 + i * 7919 + 1, tlim, t0, its[i]); });
  for (auto& t : th) t.join();
  int bi = -1;
  for (int i = 0; i < NT; i++) { fprintf(stderr, "thread %d cost %lld iters %lld\n", i, res[i].cost, its[i]); if ((bi < 0 || res[i].cost < res[bi].cost)) bi = i; }
  if (bi < 0) { fprintf(stderr, "no feasible solution found\n"); return 1; }
  writeSol(res[bi], argv[2]);
  fprintf(stderr, "best %lld\n", res[bi].cost);
  return 0;
}
