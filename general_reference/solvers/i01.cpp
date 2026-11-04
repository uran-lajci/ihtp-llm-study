#include <bits/stdc++.h>
#include "json.hpp"
using json = nlohmann::json;
using namespace std;
typedef long long ll;

static ll HW = 5000;
static ll HWM = 300;

struct Inst {
  int D, S, R, P, O, N, T, U, A, L, Q;
  vector<string> shiftNames, ageNames;
  ll wAge, wSkill, wCont, wWl, wOpen, wTrans, wDelay, wUnsch;
  vector<string> pid; vector<int> gender, age, los; vector<vector<int>> wl, sk;
  vector<int> mand, rel, last, dur, surg; vector<vector<char>> incomp; vector<int> occRoom;
  vector<vector<int>> compRooms;
  vector<string> rid; vector<int> cap;
  vector<string> nid; vector<int> nskill; vector<vector<int>> nmax;
  vector<vector<int>> working;
  vector<string> tid; vector<vector<int>> tavail;
  vector<string> uid; vector<vector<int>> umax;

  void load(const string& fn) {
    ifstream f(fn); json j; f >> j;
    D = j["days"]; L = j["skill_levels"];
    for (auto& s : j["shift_types"]) shiftNames.push_back(s);
    for (auto& s : j["age_groups"]) ageNames.push_back(s);
    A = ageNames.size(); S = D * 3;
    auto& w = j["weights"];
    wAge = w["room_mixed_age"]; wSkill = w["room_nurse_skill"]; wCont = w["continuity_of_care"];
    wWl = w["nurse_eccessive_workload"]; wOpen = w["open_operating_theater"]; wTrans = w["surgeon_transfer"];
    wDelay = w["patient_delay"]; wUnsch = w["unscheduled_optional"];
    map<string,int> rmap, smap, tmap, amap;
    for (int i = 0; i < A; i++) amap[ageNames[i]] = i;
    R = j["rooms"].size();
    for (int i = 0; i < R; i++) { rid.push_back(j["rooms"][i]["id"]); cap.push_back(j["rooms"][i]["capacity"]); rmap[rid[i]] = i; }
    U = j["surgeons"].size();
    for (int i = 0; i < U; i++) { uid.push_back(j["surgeons"][i]["id"]); smap[uid[i]] = i; umax.push_back(j["surgeons"][i]["max_surgery_time"].get<vector<int>>()); }
    T = j["operating_theaters"].size();
    for (int i = 0; i < T; i++) { tid.push_back(j["operating_theaters"][i]["id"]); tavail.push_back(j["operating_theaters"][i]["availability"].get<vector<int>>()); }
    P = j["patients"].size(); O = j["occupants"].size(); Q = P + O;
    for (auto& p : j["patients"]) {
      pid.push_back(p["id"]); gender.push_back(p["gender"] == "A" ? 0 : 1); age.push_back(amap[p["age_group"]]);
      los.push_back(p["length_of_stay"]); wl.push_back(p["workload_produced"].get<vector<int>>()); sk.push_back(p["skill_level_required"].get<vector<int>>());
      bool m = p["mandatory"]; mand.push_back(m); rel.push_back(p["surgery_release_day"]);
      last.push_back(m ? (int)p["surgery_due_day"] : D - 1);
      dur.push_back(p["surgery_duration"]); surg.push_back(smap[p["surgeon_id"]]);
      vector<char> inc(R, 0); for (auto& r : p["incompatible_room_ids"]) inc[rmap[r]] = 1;
      incomp.push_back(inc); occRoom.push_back(-1);
      vector<int> cr; for (int r = 0; r < R; r++) if (!inc[r]) cr.push_back(r); compRooms.push_back(cr);
    }
    for (auto& p : j["occupants"]) {
      pid.push_back(p["id"]); gender.push_back(p["gender"] == "A" ? 0 : 1); age.push_back(amap[p["age_group"]]);
      los.push_back(p["length_of_stay"]); wl.push_back(p["workload_produced"].get<vector<int>>()); sk.push_back(p["skill_level_required"].get<vector<int>>());
      mand.push_back(1); rel.push_back(0); last.push_back(0); dur.push_back(0); surg.push_back(-1);
      incomp.push_back(vector<char>(R, 0)); occRoom.push_back(rmap[p["room_id"]]); compRooms.push_back({});
    }
    N = j["nurses"].size();
    working.assign(S, {});
    for (int i = 0; i < N; i++) {
      auto& n = j["nurses"][i];
      nid.push_back(n["id"]); nskill.push_back(n["skill_level"]);
      vector<int> mx(S, -1);
      for (auto& ws : n["working_shifts"]) {
        int d = ws["day"]; string sh = ws["shift"]; int k = find(shiftNames.begin(), shiftNames.end(), sh) - shiftNames.begin();
        mx[d * 3 + k] = ws["max_load"]; working[d * 3 + k].push_back(i);
      }
      nmax.push_back(mx);
    }
  }
};

struct State {
  const Inst* I;
  vector<int> adm, room, ot;
  vector<int> rsN;
  vector<vector<int>> rdList;
  vector<int> rdCnt, rdG, rdAge, rsWl, rsHist, nLoad, pn, otLoad, otCnt, sgLoad, sgOt, sgDist;
  ll cost = 0;

  void init(const Inst* in) {
    I = in; const Inst& X = *I;
    adm.assign(X.P, -1); room.assign(X.P, -1); ot.assign(X.P, -1);
    rsN.assign(X.R * X.S, -1); rdList.assign(X.R * X.D, {});
    rdCnt.assign(X.R * X.D, 0); rdG.assign(X.R * X.D * 2, 0); rdAge.assign(X.R * X.D * X.A, 0);
    rsWl.assign(X.R * X.S, 0); rsHist.assign(X.R * X.S * X.L, 0); nLoad.assign(X.N * X.S, 0);
    pn.assign(X.Q * X.N, 0); otLoad.assign(X.T * X.D, 0); otCnt.assign(X.T * X.D, 0);
    sgLoad.assign(X.U * X.D, 0); sgOt.assign(X.U * X.D * X.T, 0); sgDist.assign(X.U * X.D, 0);
    cost = 0;
    for (int p = 0; p < X.P; p++) cost += X.mand[p] ? 1000000 : X.wUnsch;
  }
  inline ll roomDayCost(int r, int d) const {
    const Inst& X = *I; int i = r * X.D + d; int c = rdCnt[i]; if (!c) return 0;
    int mn = -1, mx = -1; const int* ag = &rdAge[i * X.A];
    for (int a = 0; a < X.A; a++) if (ag[a]) { if (mn < 0) mn = a; mx = a; }
    ll v = X.wAge * (mx - mn);
    v += HW * min(rdG[2 * i], rdG[2 * i + 1]);
    if (c > X.cap[r]) v += HW * (c - X.cap[r]);
    return v;
  }
  inline ll lc(int n, int s, int L) const { int m = I->nmax[n][s]; return L > m ? I->wWl * (L - m) : 0; }
  inline ll otCost(int t, int d) const { int i = t * I->D + d; ll v = otCnt[i] ? I->wOpen : 0; int ex = otLoad[i] - I->tavail[t][d]; if (ex > 0) v += HWM * ex; return v; }
  inline ll sgCost(int u, int d) const { int i = u * I->D + d; ll v = sgDist[i] > 1 ? I->wTrans * (sgDist[i] - 1) : 0; int ex = sgLoad[i] - I->umax[u][d]; if (ex > 0) v += HWM * ex; return v; }

  ll roomPart(int q, int r, int a, int sign) {
    const Inst& X = *I; ll delta = 0;
    int dEnd = min(X.D, a + X.los[q]);
    for (int d = a; d < dEnd; d++) {
      int i = r * X.D + d;
      ll before = roomDayCost(r, d);
      rdCnt[i] += sign; rdG[2 * i + X.gender[q]] += sign; rdAge[i * X.A + X.age[q]] += sign;
      if (sign > 0) rdList[i].push_back(q);
      else { auto& v = rdList[i]; for (size_t k = 0; k < v.size(); k++) if (v[k] == q) { v[k] = v.back(); v.pop_back(); break; } }
      delta += roomDayCost(r, d) - before;
      for (int sh = 0; sh < 3; sh++) {
        int s = d * 3 + sh, rl = s - a * 3; int w = X.wl[q][rl], k = X.sk[q][rl];
        int rs = r * X.S + s;
        rsWl[rs] += sign * w; rsHist[rs * X.L + k] += sign;
        int n = rsN[rs];
        if (n >= 0) {
          if (k > X.nskill[n]) delta += sign * X.wSkill * (k - X.nskill[n]);
          int Lo = nLoad[n * X.S + s]; int Ln = Lo + sign * w; delta += lc(n, s, Ln) - lc(n, s, Lo); nLoad[n * X.S + s] = Ln;
          int& c = pn[q * X.N + n];
          if (sign > 0) { if (c++ == 0) delta += X.wCont; } else { if (--c == 0) delta -= X.wCont; }
        }
      }
    }
    return delta;
  }
  ll otPart(int p, int d, int t, int sign) {
    const Inst& X = *I; int u = X.surg[p];
    ll before = otCost(t, d) + sgCost(u, d);
    int i = t * X.D + d; otLoad[i] += sign * X.dur[p]; otCnt[i] += sign;
    int j = u * X.D + d; sgLoad[j] += sign * X.dur[p];
    int& c = sgOt[j * X.T + t];
    if (sign > 0) { if (c++ == 0) sgDist[j]++; } else { if (--c == 0) sgDist[j]--; }
    return otCost(t, d) + sgCost(u, d) - before;
  }
  ll addP(int p, int d, int r, int t) {
    const Inst& X = *I;
    ll delta = roomPart(p, r, d, 1) + otPart(p, d, t, 1);
    delta += X.wDelay * (d - X.rel[p]) - (X.mand[p] ? 1000000 : X.wUnsch);
    adm[p] = d; room[p] = r; ot[p] = t; cost += delta; return delta;
  }
  ll remP(int p) {
    const Inst& X = *I; int d = adm[p], r = room[p], t = ot[p];
    ll delta = roomPart(p, r, d, -1) + otPart(p, d, t, -1);
    delta -= X.wDelay * (d - X.rel[p]) - (X.mand[p] ? 1000000 : X.wUnsch);
    adm[p] = -1; room[p] = -1; ot[p] = -1; cost += delta; return delta;
  }
  ll setNurse(int r, int s, int n2) {
    const Inst& X = *I; int rs = r * X.S + s; int n1 = rsN[rs]; if (n1 == n2) return 0;
    ll delta = 0; int d = s / 3; int w = rsWl[rs];
    const int* h = &rsHist[rs * X.L];
    auto& lst = rdList[r * X.D + d];
    if (n1 >= 0) {
      for (int k = X.nskill[n1] + 1; k < X.L; k++) delta -= X.wSkill * h[k] * (k - X.nskill[n1]);
      int Lo = nLoad[n1 * X.S + s]; delta += lc(n1, s, Lo - w) - lc(n1, s, Lo); nLoad[n1 * X.S + s] = Lo - w;
      for (int q : lst) if (--pn[q * X.N + n1] == 0) delta -= X.wCont;
    }
    for (int k = X.nskill[n2] + 1; k < X.L; k++) delta += X.wSkill * h[k] * (k - X.nskill[n2]);
    int Lo = nLoad[n2 * X.S + s]; delta += lc(n2, s, Lo + w) - lc(n2, s, Lo); nLoad[n2 * X.S + s] = Lo + w;
    for (int q : lst) if (pn[q * X.N + n2]++ == 0) delta += X.wCont;
    rsN[rs] = n2; cost += delta; return delta;
  }
  bool feasible() const {
    const Inst& X = *I;
    for (int r = 0; r < X.R; r++) for (int d = 0; d < X.D; d++) { int i = r * X.D + d; if (rdCnt[i] > X.cap[r] || (rdG[2*i] && rdG[2*i+1])) return false; }
    for (int t = 0; t < X.T; t++) for (int d = 0; d < X.D; d++) if (otLoad[t * X.D + d] > X.tavail[t][d]) return false;
    for (int u = 0; u < X.U; u++) for (int d = 0; d < X.D; d++) if (sgLoad[u * X.D + d] > X.umax[u][d]) return false;
    for (int p = 0; p < X.P; p++) if (X.mand[p] && adm[p] < 0) return false;
    for (int r = 0; r < X.R; r++) for (int s = 0; s < X.S; s++) if (rdCnt[r * X.D + s / 3] && rsN[r * X.S + s] < 0) return false;
    return true;
  }
};

struct Sol { vector<int> adm, room, ot, rsN; ll cost = LLONG_MAX; };

void writeSol(const Inst& X, const Sol& s, const string& fn) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < X.P; p++) {
    json q; q["id"] = X.pid[p];
    if (s.adm[p] < 0) q["admission_day"] = "none";
    else { q["admission_day"] = s.adm[p]; q["room"] = X.rid[s.room[p]]; q["operating_theater"] = X.tid[s.ot[p]]; }
    j["patients"].push_back(q);
  }
  // compute occupancy
  vector<int> occ(X.R * X.D, 0);
  for (int p = 0; p < X.Q; p++) {
    int a, r; if (p < X.P) { a = s.adm[p]; r = s.room[p]; if (a < 0) continue; } else { a = 0; r = X.occRoom[p]; }
    for (int d = a; d < min(X.D, a + X.los[p]); d++) occ[r * X.D + d]++;
  }
  j["nurses"] = json::array();
  for (int n = 0; n < X.N; n++) {
    json nj; nj["id"] = X.nid[n]; nj["assignments"] = json::array();
    for (int sft = 0; sft < X.S; sft++) {
      if (X.nmax[n][sft] < 0) continue;
      json a; a["day"] = sft / 3; a["shift"] = X.shiftNames[sft % 3]; a["rooms"] = json::array();
      for (int r = 0; r < X.R; r++) if (s.rsN[r * X.S + sft] == n && occ[r * X.D + sft / 3] > 0) a["rooms"].push_back(X.rid[r]);
      nj["assignments"].push_back(a);
    }
    j["nurses"].push_back(nj);
  }
  ofstream f(fn); f << j.dump(2);
}

typedef chrono::steady_clock Clock;

struct Worker {
  const Inst* I; State st; mt19937_64 rng; Sol best;
  Clock::time_point t0, tEnd;
  int ri(int n) { return (int)(rng() % (uint64_t)n); }
  double rd() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }
  void snapshot() { best.adm = st.adm; best.room = st.room; best.ot = st.ot; best.rsN = st.rsN; best.cost = st.cost; }

  void construct() {
    const Inst& X = *I;
    st.init(I);
    for (int r = 0; r < X.R; r++) for (int s = 0; s < X.S; s++) if (!X.working[s].empty()) st.setNurse(r, s, X.working[s][ri(X.working[s].size())]);
    for (int q = X.P; q < X.Q; q++) st.roomPart(q, X.occRoom[q], 0, 1);
    st.cost = 0; // recompute baseline
    // recompute total cost properly
    recomputeCost();
    vector<int> order(X.P); iota(order.begin(), order.end(), 0);
    shuffle(order.begin(), order.end(), rng);
    stable_sort(order.begin(), order.end(), [&](int a, int b) { if (X.mand[a] != X.mand[b]) return X.mand[a] > X.mand[b]; return X.last[a] - X.rel[a] < X.last[b] - X.rel[b]; });
    for (int p : order) {
      ll bestD = LLONG_MAX; int bd = -1, br = -1, bt = -1;
      for (int d = X.rel[p]; d <= X.last[p]; d++) for (int r : X.compRooms[p]) for (int t = 0; t < X.T; t++) {
        ll dl = st.addP(p, d, r, t); st.remP(p);
        if (dl < bestD) { bestD = dl; bd = d; br = r; bt = t; }
      }
      if (bd >= 0 && (X.mand[p] || bestD < 0)) st.addP(p, bd, br, bt);
    }
  }
  void loadSol(const Sol& so) {
    const Inst& X = *I;
    st.init(I);
    for (int r = 0; r < X.R; r++) for (int s = 0; s < X.S; s++) if (so.rsN[r * X.S + s] >= 0) st.setNurse(r, s, so.rsN[r * X.S + s]);
    for (int q = X.P; q < X.Q; q++) st.roomPart(q, X.occRoom[q], 0, 1);
    for (int p = 0; p < X.P; p++) if (so.adm[p] >= 0) st.addP(p, so.adm[p], so.room[p], so.ot[p]);
    recomputeCost();
  }
  void recomputeCost() {
    const Inst& X = *I; ll c = 0;
    for (int r = 0; r < X.R; r++) for (int d = 0; d < X.D; d++) c += st.roomDayCost(r, d);
    for (int t = 0; t < X.T; t++) for (int d = 0; d < X.D; d++) c += st.otCost(t, d);
    for (int u = 0; u < X.U; u++) for (int d = 0; d < X.D; d++) c += st.sgCost(u, d);
    for (int n = 0; n < X.N; n++) for (int s = 0; s < X.S; s++) if (X.nmax[n][s] >= 0) c += st.lc(n, s, st.nLoad[n * X.S + s]);
    for (int r = 0; r < X.R; r++) for (int s = 0; s < X.S; s++) { int n = st.rsN[r * X.S + s]; if (n < 0) continue; for (int k = X.nskill[n] + 1; k < X.L; k++) c += X.wSkill * st.rsHist[(r * X.S + s) * X.L + k] * (k - X.nskill[n]); }
    for (int q = 0; q < X.Q; q++) for (int n = 0; n < X.N; n++) if (st.pn[q * X.N + n]) c += X.wCont;
    for (int p = 0; p < X.P; p++) { if (st.adm[p] < 0) c += X.mand[p] ? 1000000 : X.wUnsch; else c += X.wDelay * (st.adm[p] - X.rel[p]); }
    st.cost = c;
  }

  vector<array<int,3>> undo;
  Sol* gbest; mutex* gmu;
  void run(double T0, double T1, double segLen, double reheat) {
    int seg = 0;
    auto fullEnd = tEnd;
    tEnd = t0 + chrono::duration_cast<Clock::duration>((fullEnd - t0) * (1.0 - polishFrac));
    while (Clock::now() + chrono::milliseconds(500) < tEnd) {
      double tt0 = T0;
      if (seg == 0 || reheat <= 0) construct();
      else { Sol g; { lock_guard<mutex> lk(*gmu); g = *gbest; } if (g.cost < LLONG_MAX) { loadSol(g); tt0 = T0 * reheat; } else construct(); }
      auto segEnd = Clock::now() + chrono::milliseconds((ll)(segLen * 1000));
      if (segEnd + chrono::milliseconds((ll)(segLen * 500)) > tEnd) segEnd = tEnd;
      anneal(tt0, T1, segEnd);
      { lock_guard<mutex> lk(*gmu); if (best.cost < gbest->cost) *gbest = best; }
      seg++;
    }
    tEnd = fullEnd;
    if (polishFrac > 0) {
      Sol g; { lock_guard<mutex> lk(*gmu); g = *gbest; }
      if (g.cost < LLONG_MAX) {
        loadSol(g); fprintf(stderr, "prepolish %lld\n", g.cost); anneal(polishT0, 0.3, tEnd, true);
        { lock_guard<mutex> lk(*gmu); if (best.cost < gbest->cost) *gbest = best; }
      }
    }
  }
  double polishFrac = 0.02, polishT0 = 5; int patShare = 750;
  void anneal(double T0, double T1, Clock::time_point segEnd, bool nurseOnly = false) {
    const Inst& X = *I;
    if (st.cost < best.cost && st.feasible()) snapshot();
    ll iter = 0; double T = T0;
    auto startRun = Clock::now();
    double runLen = chrono::duration<double>(segEnd - startRun).count();
    while (true) {
      if ((iter & 1023) == 0) {
        auto now = Clock::now(); if (now >= segEnd) break;
        double frac = chrono::duration<double>(now - startRun).count() / runLen;
        T = T0 * pow(T1 / T0, frac);
      }
      iter++;
      int mv;
      if (nurseOnly) mv = 45 + ri(55);
      else { int x = ri(1000); mv = x < patShare ? x * 45 / patShare : 45 + (x - patShare) * 55 / (1000 - patShare); }
      ll before = st.cost;
      if (mv < 30) {
        int p = ri(X.P);
        if (X.rel[p] > X.last[p] || X.compRooms[p].empty()) continue;
        int od = st.adm[p], orr = st.room[p], ot = st.ot[p];
        if (od >= 0 && !X.mand[p] && ri(10) == 0) {
          ll dl = st.remP(p);
          if (dl <= 0 || rd() < exp(-dl / T)) {} else st.addP(p, od, orr, ot);
        } else {
          int nd = od, nr = orr, nt = ot;
          if (od < 0) { nd = X.rel[p] + ri(X.last[p] - X.rel[p] + 1); nr = X.compRooms[p][ri(X.compRooms[p].size())]; nt = ri(X.T); }
          else {
            int k = ri(5);
            if (k == 4) { nd = od + (ri(2) ? 1 : -1); if (nd < X.rel[p] || nd > X.last[p]) continue; }
            if (k == 0 || k == 3) nd = X.rel[p] + ri(X.last[p] - X.rel[p] + 1);
            if (k == 1 || k == 3) nr = X.compRooms[p][ri(X.compRooms[p].size())];
            if (k == 2 || k == 3) nt = ri(X.T);
            if (nd == od && nr == orr && nt == ot) continue;
          }
          ll dl = 0; if (od >= 0) dl += st.remP(p); dl += st.addP(p, nd, nr, nt);
          if (dl <= 0 || rd() < exp(-dl / T)) {} else { st.remP(p); if (od >= 0) st.addP(p, od, orr, ot); }
        }
      } else if (mv < 40) {
        // full swap of assignment between p and q (one may be unscheduled)
        int p = ri(X.P), q = ri(X.P);
        if (p == q) continue;
        int dp = st.adm[p], rp = st.room[p], tp = st.ot[p], dq = st.adm[q], rq = st.room[q], tq = st.ot[q];
        if (dp < 0 && dq < 0) continue;
        if (dp < 0 && X.mand[q]) continue;
        if (dq < 0 && X.mand[p]) continue;
        if (dq >= 0 && (dq < X.rel[p] || dq > X.last[p] || X.incomp[p][rq])) continue;
        if (dp >= 0 && (dp < X.rel[q] || dp > X.last[q] || X.incomp[q][rp])) continue;
        ll dl = 0;
        if (dp >= 0) dl += st.remP(p);
        if (dq >= 0) dl += st.remP(q);
        if (dq >= 0) dl += st.addP(p, dq, rq, tq);
        if (dp >= 0) dl += st.addP(q, dp, rp, tp);
        if (dl <= 0 || rd() < exp(-dl / T)) {} else {
          if (st.adm[p] >= 0) st.remP(p);
          if (st.adm[q] >= 0) st.remP(q);
          if (dp >= 0) st.addP(p, dp, rp, tp);
          if (dq >= 0) st.addP(q, dq, rq, tq);
        }
      } else if (mv < 45) {
        int p = ri(X.P), q = ri(X.P);
        if (p == q || st.adm[p] < 0 || st.adm[q] < 0) continue;
        int rp = st.room[p], rq = st.room[q];
        if (rp == rq || X.incomp[p][rq] || X.incomp[q][rp]) continue;
        int dp = st.adm[p], tp = st.ot[p], dq = st.adm[q], tq = st.ot[q];
        ll dl = st.remP(p) + st.remP(q) + st.addP(p, dp, rq, tp) + st.addP(q, dq, rp, tq);
        if (dl <= 0 || rd() < exp(-dl / T)) {} else { st.remP(p); st.remP(q); st.addP(p, dp, rp, tp); st.addP(q, dq, rq, tq); }
      } else if (mv < 58) {
        // patient-centric nurse move
        int q = ri(X.Q); int a, r;
        if (q < X.P) { a = st.adm[q]; r = st.room[q]; if (a < 0) continue; } else { a = 0; r = X.occRoom[q]; }
        int sEnd = min(X.S, (a + X.los[q]) * 3);
        int s0 = a * 3 + ri(sEnd - a * 3);
        auto& w = X.working[s0]; if (w.size() < 2) continue;
        int n = w[ri(w.size())];
        undo.clear(); ll dl = 0;
        for (int s2 = a * 3; s2 < sEnd; s2++) {
          if (X.nmax[n][s2] < 0) continue;
          int o = st.rsN[r * X.S + s2]; if (o == n) continue;
          undo.push_back({r, s2, o}); dl += st.setNurse(r, s2, n);
        }
        if (undo.empty()) continue;
        if (dl <= 0 || rd() < exp(-dl / T)) {} else for (int k = (int)undo.size() - 1; k >= 0; k--) st.setNurse(undo[k][0], undo[k][1], undo[k][2]);
      } else if (mv < 70) {
        int r = ri(X.R), s = ri(X.S);
        auto& w = X.working[s]; if (w.size() < 2) continue;
        int o = st.rsN[r * X.S + s]; int n = w[ri(w.size())]; if (n == o) continue;
        ll dl = st.setNurse(r, s, n);
        if (dl <= 0 || rd() < exp(-dl / T)) {} else st.setNurse(r, s, o);
      } else if (mv < 88) {
        int r = ri(X.R), s = ri(X.S);
        auto& w = X.working[s]; if (w.size() < 2) continue;
        int n = w[ri(w.size())];
        int len = 1 + ri(12);
        undo.clear(); ll dl = 0;
        for (int s2 = s; s2 < min(X.S, s + len); s2++) {
          if (X.nmax[n][s2] < 0) continue;
          int o = st.rsN[r * X.S + s2]; if (o == n) continue;
          undo.push_back({r, s2, o}); dl += st.setNurse(r, s2, n);
        }
        if (undo.empty()) continue;
        if (dl <= 0 || rd() < exp(-dl / T)) {} else for (int k = (int)undo.size() - 1; k >= 0; k--) st.setNurse(undo[k][0], undo[k][1], undo[k][2]);
      } else {
        int r1 = ri(X.R), r2 = ri(X.R), s = ri(X.S); if (r1 == r2) continue;
        int n1 = st.rsN[r1 * X.S + s], n2 = st.rsN[r2 * X.S + s]; if (n1 == n2 || n1 < 0 || n2 < 0) continue;
        ll dl = st.setNurse(r1, s, n2) + st.setNurse(r2, s, n1);
        if (dl <= 0 || rd() < exp(-dl / T)) {} else { st.setNurse(r2, s, n2); st.setNurse(r1, s, n1); }
      }
      if (st.cost < best.cost && st.cost < before) {
        if (st.feasible()) snapshot();
      }
    }
    iters += iter;
  }
  ll iters = 0;
};

int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  auto t0 = Clock::now();
  string inF = argv[1], outF = argv[2]; double tl = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  Inst X; X.load(inF);
  if (getenv("HW")) HW = atoll(getenv("HW")); if (getenv("HWM")) HWM = atoll(getenv("HWM"));
  double margin = min(5.0, tl * 0.05);
  auto tEnd = t0 + chrono::milliseconds((ll)((tl - margin) * 1000));
  int NT = 4;
  vector<Worker> W(NT); Sol gbest; mutex gmu;
  vector<thread> th;
  for (int i = 0; i < NT; i++) {
    W[i].I = &X; W[i].rng.seed(seed * 1000003ULL + i * 7919ULL + 1); W[i].t0 = t0; W[i].tEnd = tEnd;
    double T0 = getenv("T0") ? atof(getenv("T0")) : 500.0, T1 = getenv("T1") ? atof(getenv("T1")) : 0.15;
    double seg = getenv("SEG") ? atof(getenv("SEG")) : tl;
    double reh = getenv("REH") ? atof(getenv("REH")) : 0.1;
    W[i].gbest = &gbest; W[i].gmu = &gmu;
    if (getenv("PS")) W[i].patShare = atoi(getenv("PS"));
    if (getenv("PF")) W[i].polishFrac = atof(getenv("PF"));
    if (getenv("PT")) W[i].polishT0 = atof(getenv("PT"));
    th.emplace_back([&, i, T0, T1, seg, reh]() { W[i].run(T0, T1, seg, reh); });
  }
  for (auto& t : th) t.join();
  int bi = -1;
  for (int i = 0; i < NT; i++) { fprintf(stderr, "worker %d cost %lld iters %lld\n", i, W[i].best.cost, W[i].iters); if (W[i].best.cost < LLONG_MAX && (bi < 0 || W[i].best.cost < W[bi].best.cost)) bi = i; }
  if (bi < 0) { // fallback: output current state of worker 0
    W[0].snapshot(); bi = 0; fprintf(stderr, "no feasible found\n");
  }
  writeSol(X, W[bi].best, outF);
  fprintf(stderr, "best %lld\n", W[bi].best.cost);
  return 0;
}
