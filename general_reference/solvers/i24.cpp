// IHTP solver: simulated annealing with incremental evaluation, multi-threaded restarts.
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

static const long long BIG = 100000; // penalty for unscheduled mandatory

struct Inst {
  int D, S, R, T, N, P, O, A, SK, NS = 3, SU;
  long long w[8];
  vector<string> shiftNames, ageNames;
  vector<string> pid, rid, tid, nid, sid;
  vector<int> cap;
  vector<vector<int>> otAvail, surgMax;
  vector<int> nskill;
  vector<vector<int>> nmax; // [n][s] -1 if not working
  vector<vector<int>> workingNurses; // [s]
  // persons: 0..P-1 patients, P..P+O-1 occupants
  vector<int> los, age, gen, rel, due, dur, surg, mand, occRoom;
  vector<vector<int>> wl, sk;
  vector<vector<char>> incompat; // [p][r]
  vector<vector<int>> compatRooms;
};
Inst I;

static int findIdx(const vector<string>& v, const string& s) {
  for (size_t i = 0; i < v.size(); i++) if (v[i] == s) return (int)i;
  return -1;
}

void readInst(const string& fn) {
  ifstream is(fn); json j; is >> j;
  I.D = j["days"]; I.SK = j["skill_levels"];
  for (auto& x : j["shift_types"]) I.shiftNames.push_back(x);
  for (auto& x : j["age_groups"]) I.ageNames.push_back(x);
  I.NS = I.shiftNames.size(); I.A = I.ageNames.size(); I.S = I.D * I.NS;
  auto& W = j["weights"];
  I.w[0] = W["room_mixed_age"]; I.w[1] = W["room_nurse_skill"]; I.w[2] = W["continuity_of_care"];
  I.w[3] = W["nurse_eccessive_workload"]; I.w[4] = W["open_operating_theater"]; I.w[5] = W["surgeon_transfer"];
  I.w[6] = W["patient_delay"]; I.w[7] = W["unscheduled_optional"];
  for (auto& r : j["rooms"]) { I.rid.push_back(r["id"]); I.cap.push_back(r["capacity"]); }
  I.R = I.rid.size();
  for (auto& t : j["operating_theaters"]) { I.tid.push_back(t["id"]); vector<int> a; for (auto& x : t["availability"]) a.push_back(x); I.otAvail.push_back(a); }
  I.T = I.tid.size();
  for (auto& s : j["surgeons"]) { I.sid.push_back(s["id"]); vector<int> a; for (auto& x : s["max_surgery_time"]) a.push_back(x); I.surgMax.push_back(a); }
  I.SU = I.sid.size();
  I.workingNurses.assign(I.S, {});
  for (auto& n : j["nurses"]) {
    I.nid.push_back(n["id"]); I.nskill.push_back(n["skill_level"]);
    vector<int> m(I.S, -1);
    for (auto& ws : n["working_shifts"]) { int s = (int)ws["day"] * I.NS + findIdx(I.shiftNames, ws["shift"]); m[s] = ws["max_load"]; }
    I.nmax.push_back(m);
  }
  I.N = I.nid.size();
  for (int n = 0; n < I.N; n++) for (int s = 0; s < I.S; s++) if (I.nmax[n][s] >= 0) I.workingNurses[s].push_back(n);
  I.P = j["patients"].size(); I.O = j["occupants"].size();
  int TOT = I.P + I.O;
  I.los.resize(TOT); I.age.resize(TOT); I.gen.resize(TOT); I.rel.assign(TOT, 0); I.due.assign(TOT, 0); I.dur.assign(TOT, 0);
  I.surg.assign(TOT, -1); I.mand.assign(TOT, 1); I.occRoom.assign(TOT, -1); I.wl.resize(TOT); I.sk.resize(TOT);
  I.incompat.assign(TOT, vector<char>(I.R, 0)); I.compatRooms.resize(TOT);
  int i = 0;
  for (auto& p : j["patients"]) {
    I.pid.push_back(p["id"]);
    I.mand[i] = p["mandatory"] ? 1 : 0;
    I.gen[i] = p["gender"] == "A" ? 0 : 1;
    I.age[i] = findIdx(I.ageNames, p["age_group"]);
    I.los[i] = p["length_of_stay"];
    I.rel[i] = p["surgery_release_day"];
    I.due[i] = I.mand[i] ? (int)p["surgery_due_day"] : I.D - 1;
    if (I.due[i] > I.D - 1) I.due[i] = I.D - 1;
    I.dur[i] = p["surgery_duration"];
    I.surg[i] = findIdx(I.sid, p["surgeon_id"]);
    if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
      for (auto& r : p["incompatible_room_ids"]) I.incompat[i][findIdx(I.rid, r)] = 1;
    for (auto& x : p["workload_produced"]) I.wl[i].push_back(x);
    for (auto& x : p["skill_level_required"]) I.sk[i].push_back(x);
    for (int r = 0; r < I.R; r++) if (!I.incompat[i][r]) I.compatRooms[i].push_back(r);
    i++;
  }
  for (auto& p : j["occupants"]) {
    I.pid.push_back(p["id"]);
    I.gen[i] = p["gender"] == "A" ? 0 : 1;
    I.age[i] = findIdx(I.ageNames, p["age_group"]);
    I.los[i] = p["length_of_stay"];
    I.occRoom[i] = findIdx(I.rid, p["room_id"]);
    for (auto& x : p["workload_produced"]) I.wl[i].push_back(x);
    for (auto& x : p["skill_level_required"]) I.sk[i].push_back(x);
    i++;
  }
}

struct Sol {
  vector<int> ad, room, ot; // persons
  vector<int> rsn; // [r*S+s]
};

struct State {
  int D, S, R, T, N, P, O, A, NS, TOT;
  vector<int> ad, room, ot;
  vector<int> rsn;
  vector<vector<int>> rdList; // [r*D+d]
  vector<int> rdGen; // [(r*D+d)*2+g]
  vector<int> rdAge; // [(r*D+d)*A+a]
  vector<int> nload; // [n*S+s]
  vector<int> pnc; // [i*N+n]
  vector<int> otLoad, otCnt; // [t*D+d]
  vector<int> sLoad; // [su*D+d]
  vector<int> sOt; // [(su*D+d)*T+t]
  vector<int> sDist; // [su*D+d]
  long long cost = 0;
  mt19937_64 rng;

  void init(uint64_t seed) {
    rng.seed(seed);
    D = I.D; S = I.S; R = I.R; T = I.T; N = I.N; P = I.P; O = I.O; A = I.A; NS = I.NS; TOT = P + O;
    ad.assign(TOT, -1); room.assign(TOT, -1); ot.assign(TOT, -1);
    rsn.assign(R * S, -1);
    rdList.assign(R * D, {}); rdGen.assign(R * D * 2, 0); rdAge.assign(R * D * A, 0);
    nload.assign(N * S, 0); pnc.assign(TOT * N, 0);
    otLoad.assign(T * D, 0); otCnt.assign(T * D, 0);
    sLoad.assign(I.SU * D, 0); sOt.assign(I.SU * D * T, 0); sDist.assign(I.SU * D, 0);
    cost = 0;
    for (int r = 0; r < R; r++) for (int s = 0; s < S; s++) {
      auto& wn = I.workingNurses[s];
      rsn[r * S + s] = wn.empty() ? -1 : wn[rng() % wn.size()];
    }
    for (int i = 0; i < P; i++) cost += I.mand[i] ? BIG : I.w[7];
    for (int i = P; i < TOT; i++) cost += insertP(i, 0, I.occRoom[i], -1);
  }
  inline int ri(int n) { return (int)(rng() % (uint64_t)n); }
  inline double rf() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }

  inline long long ageCost(int rd) {
    int* a = &rdAge[rd * A];
    int mn = -1, mx = -1;
    for (int k = 0; k < A; k++) if (a[k]) { if (mn < 0) mn = k; mx = k; }
    return mn < 0 ? 0 : mx - mn;
  }
  inline long long excess(int n, int s) { int e = nload[n * S + s] - I.nmax[n][s]; return e > 0 ? e : 0; }

  bool feasible(int p, int d, int r, int t) {
    if (d < I.rel[p] || d > I.due[p]) return false;
    if (I.incompat[p][r]) return false;
    int su = I.surg[p];
    if (sLoad[su * D + d] + I.dur[p] > I.surgMax[su][d]) return false;
    if (otLoad[t * D + d] + I.dur[p] > I.otAvail[t][d]) return false;
    int e = min(D, d + I.los[p]); int g = I.gen[p];
    for (int dd = d; dd < e; dd++) {
      int rd = r * D + dd;
      if ((int)rdList[rd].size() >= I.cap[r]) return false;
      if (rdGen[rd * 2 + 1 - g]) return false;
    }
    return true;
  }

  long long insertP(int p, int d, int r, int t) {
    long long delta = 0;
    ad[p] = d; room[p] = r; ot[p] = t;
    if (p < P) {
      delta -= I.mand[p] ? BIG : I.w[7];
      delta += I.w[6] * (d - I.rel[p]);
      int td = t * D + d;
      if (otCnt[td]++ == 0) delta += I.w[4];
      otLoad[td] += I.dur[p];
      int sd = I.surg[p] * D + d;
      sLoad[sd] += I.dur[p];
      if (sOt[sd * T + t]++ == 0) { if (sDist[sd] >= 1) delta += I.w[5]; sDist[sd]++; }
    }
    int e = min(D, d + I.los[p]);
    int* pc = &pnc[p * N];
    for (int dd = d; dd < e; dd++) {
      int rd = r * D + dd;
      long long oa = ageCost(rd);
      rdAge[rd * A + I.age[p]]++; rdGen[rd * 2 + I.gen[p]]++; rdList[rd].push_back(p);
      delta += I.w[0] * (ageCost(rd) - oa);
      for (int k = 0; k < NS; k++) {
        int s = dd * NS + k, rl = s - d * NS;
        int n = rsn[r * S + s];
        int dif = I.sk[p][rl] - I.nskill[n]; if (dif > 0) delta += I.w[1] * dif;
        long long oe = excess(n, s); nload[n * S + s] += I.wl[p][rl]; delta += I.w[3] * (excess(n, s) - oe);
        if (pc[n]++ == 0) delta += I.w[2];
      }
    }
    return delta;
  }
  long long removeP(int p) {
    long long delta = 0;
    int d = ad[p], r = room[p], t = ot[p];
    if (p < P) {
      delta += I.mand[p] ? BIG : I.w[7];
      delta -= I.w[6] * (d - I.rel[p]);
      int td = t * D + d;
      if (--otCnt[td] == 0) delta -= I.w[4];
      otLoad[td] -= I.dur[p];
      int sd = I.surg[p] * D + d;
      sLoad[sd] -= I.dur[p];
      if (--sOt[sd * T + t] == 0) { sDist[sd]--; if (sDist[sd] >= 1) delta -= I.w[5]; }
    }
    int e = min(D, d + I.los[p]);
    int* pc = &pnc[p * N];
    for (int dd = d; dd < e; dd++) {
      int rd = r * D + dd;
      long long oa = ageCost(rd);
      rdAge[rd * A + I.age[p]]--; rdGen[rd * 2 + I.gen[p]]--;
      auto& L = rdList[rd]; for (size_t q = 0; q < L.size(); q++) if (L[q] == p) { L[q] = L.back(); L.pop_back(); break; }
      delta += I.w[0] * (ageCost(rd) - oa);
      for (int k = 0; k < NS; k++) {
        int s = dd * NS + k, rl = s - d * NS;
        int n = rsn[r * S + s];
        int dif = I.sk[p][rl] - I.nskill[n]; if (dif > 0) delta -= I.w[1] * dif;
        long long oe = excess(n, s); nload[n * S + s] -= I.wl[p][rl]; delta += I.w[3] * (excess(n, s) - oe);
        if (--pc[n] == 0) delta -= I.w[2];
      }
    }
    ad[p] = -1; room[p] = -1; ot[p] = -1;
    return delta;
  }
  long long setNurse(int r, int s, int n2) {
    int n1 = rsn[r * S + s];
    if (n1 == n2) return 0;
    long long delta = 0;
    int d = s / NS;
    int Wt = 0;
    for (int p : rdList[r * D + d]) {
      int rl = s - ad[p] * NS;
      int dif1 = I.sk[p][rl] - I.nskill[n1], dif2 = I.sk[p][rl] - I.nskill[n2];
      delta += I.w[1] * (max(0, dif2) - max(0, dif1));
      Wt += I.wl[p][rl];
      int* pc = &pnc[p * N];
      if (--pc[n1] == 0) delta -= I.w[2];
      if (pc[n2]++ == 0) delta += I.w[2];
    }
    if (Wt) {
      long long o1 = excess(n1, s), o2 = excess(n2, s);
      nload[n1 * S + s] -= Wt; nload[n2 * S + s] += Wt;
      delta += I.w[3] * (excess(n1, s) + excess(n2, s) - o1 - o2);
    }
    rsn[r * S + s] = n2;
    return delta;
  }

  long long fullCost() {
    // recompute from scratch for verification
    long long c = 0;
    for (int p = 0; p < P; p++) {
      if (ad[p] < 0) c += I.mand[p] ? BIG : I.w[7];
      else c += I.w[6] * (ad[p] - I.rel[p]);
    }
    for (int t = 0; t < T; t++) for (int d = 0; d < D; d++) if (otCnt[t * D + d]) c += I.w[4];
    for (int su = 0; su < I.SU; su++) for (int d = 0; d < D; d++) { int k = 0; for (int t = 0; t < T; t++) if (sOt[(su * D + d) * T + t]) k++; if (k > 1) c += I.w[5] * (k - 1); }
    for (int rd = 0; rd < R * D; rd++) c += I.w[0] * ageCost(rd);
    vector<int> load(N * S, 0);
    for (int r = 0; r < R; r++) for (int s = 0; s < S; s++) {
      int n = rsn[r * S + s];
      for (int p : rdList[r * D + s / NS]) { int rl = s - ad[p] * NS; c += I.w[1] * max(0, I.sk[p][rl] - I.nskill[n]); load[n * S + s] += I.wl[p][rl]; }
    }
    for (int n = 0; n < N; n++) for (int s = 0; s < S; s++) if (I.nmax[n][s] >= 0) c += I.w[3] * max(0, load[n * S + s] - I.nmax[n][s]);
    for (int p = 0; p < TOT; p++) if (ad[p] >= 0) {
      set<int> st; int e = min(D, ad[p] + I.los[p]);
      for (int s = ad[p] * NS; s < e * NS; s++) st.insert(rsn[room[p] * S + s]);
      c += I.w[2] * st.size();
    }
    return c;
  }

  // try to make (p,d,r,t) feasible by ejecting optional patients; returns false if impossible.
  bool eject(int p, int d, int r, int t, vector<array<int,4>>& ej, long long& delta, int maxEj, bool allowM) {
    if (d < I.rel[p] || d > I.due[p] || I.incompat[p][r]) return false;
    int su = I.surg[p];
    int e = min(D, d + I.los[p]); int g = I.gen[p];
    static thread_local vector<int> cand;
    for (int guard = 0; guard < maxEj + 1; guard++) {
      cand.clear();
      if (sLoad[su * D + d] + I.dur[p] > I.surgMax[su][d]) {
        for (int q = 0; q < P; q++) if (ad[q] == d && I.surg[q] == su && (allowM || !I.mand[q])) cand.push_back(q);
      } else if (otLoad[t * D + d] + I.dur[p] > I.otAvail[t][d]) {
        for (int q = 0; q < P; q++) if (ad[q] == d && ot[q] == t && (allowM || !I.mand[q])) cand.push_back(q);
      } else {
        for (int dd = d; dd < e && cand.empty(); dd++) {
          int rd = r * D + dd;
          if (rdGen[rd * 2 + 1 - g]) { for (int q : rdList[rd]) if (q < P && (allowM || !I.mand[q]) && I.gen[q] != g) cand.push_back(q); if (cand.empty()) return false; }
          else if ((int)rdList[rd].size() >= I.cap[r]) { for (int q : rdList[rd]) if (q < P && (allowM || !I.mand[q])) cand.push_back(q); if (cand.empty()) return false; }
        }
        if (cand.empty()) return true;
      }
      if (cand.empty() || (int)ej.size() >= maxEj) return false;
      int q = cand[rng() % cand.size()];
      ej.push_back({q, ad[q], room[q], ot[q]});
      delta += removeP(q);
    }
    return false;
  }
  void load(const Sol& so) {
    uint64_t sd = rng();
    init(sd);
    rsn = so.rsn;
    // recompute: reinit structures with given nurses
    ad.assign(TOT, -1); room.assign(TOT, -1); ot.assign(TOT, -1);
    rdList.assign(R * D, {}); fill(rdGen.begin(), rdGen.end(), 0); fill(rdAge.begin(), rdAge.end(), 0);
    fill(nload.begin(), nload.end(), 0); fill(pnc.begin(), pnc.end(), 0);
    fill(otLoad.begin(), otLoad.end(), 0); fill(otCnt.begin(), otCnt.end(), 0);
    fill(sLoad.begin(), sLoad.end(), 0); fill(sOt.begin(), sOt.end(), 0); fill(sDist.begin(), sDist.end(), 0);
    cost = 0;
    for (int i = 0; i < P; i++) cost += I.mand[i] ? BIG : I.w[7];
    for (int i = P; i < TOT; i++) cost += insertP(i, 0, I.occRoom[i], -1);
    for (int i = 0; i < P; i++) if (so.ad[i] >= 0) cost += insertP(i, so.ad[i], so.room[i], so.ot[i]);
  }
  int pickOT(int p, int d) {
    if (rng() & 1) return ri(T);
    int su = I.surg[p], sd = su * D + d;
    int c[16], nc = 0;
    for (int t = 0; t < T && nc < 16; t++) if (sOt[sd * T + t] > 0 && otLoad[t * D + d] + I.dur[p] <= I.otAvail[t][d]) c[nc++] = t;
    if (nc) return c[ri(nc)];
    for (int t = 0; t < T && nc < 16; t++) if (otCnt[t * D + d] > 0 && otLoad[t * D + d] + I.dur[p] <= I.otAvail[t][d]) c[nc++] = t;
    if (nc) return c[ri(nc)];
    return ri(T);
  }
  Sol snapshot() { return Sol{ad, room, ot, rsn}; }

  // best-insertion greedy for p; returns true if inserted
  bool greedyInsert(int p) {
    long long bestD = LLONG_MAX; int bd = -1, br = -1, bt = -1;
    for (int d = I.rel[p]; d <= I.due[p]; d++) for (int r : I.compatRooms[p]) for (int t = 0; t < T; t++) {
      if (!feasible(p, d, r, t)) continue;
      long long di = insertP(p, d, r, t); removeP(p);
      if (di < bestD) { bestD = di; bd = d; br = r; bt = t; }
    }
    if (bd < 0) return false;
    cost += insertP(p, bd, br, bt);
    return true;
  }
};

struct Result { long long cost; Sol sol; };
mutex gmx; long long gBest = LLONG_MAX; Sol gSol;
int NSYNC = 15;
string gOutF;
void writeSol(const Sol& s, const string& fn);

void writeSol(const Sol& s, const string& fn) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json x; x["id"] = I.pid[p];
    if (s.ad[p] < 0) x["admission_day"] = "none";
    else { x["admission_day"] = s.ad[p]; x["room"] = I.rid[s.room[p]]; x["operating_theater"] = I.tid[s.ot[p]]; }
    j["patients"].push_back(x);
  }
  // occupied room-days
  vector<vector<char>> occ(I.R, vector<char>(I.D, 0));
  for (int p = 0; p < I.P + I.O; p++) if (s.ad[p] >= 0) for (int d = s.ad[p]; d < min(I.D, s.ad[p] + I.los[p]); d++) occ[s.room[p]][d] = 1;
  j["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json x; x["id"] = I.nid[n]; x["assignments"] = json::array();
    for (int sh = 0; sh < I.S; sh++) {
      if (I.nmax[n][sh] < 0) continue;
      json rooms = json::array();
      for (int r = 0; r < I.R; r++) if (s.rsn[r * I.S + sh] == n && occ[r][sh / I.NS]) rooms.push_back(I.rid[r]);
      json a; a["day"] = sh / I.NS; a["shift"] = I.shiftNames[sh % I.NS]; a["rooms"] = rooms;
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  string tmp = fn + ".tmp";
  { ofstream os(tmp); os << j.dump(1); }
  rename(tmp.c_str(), fn.c_str());
}

using Clock = chrono::steady_clock;
Clock::time_point T0;
double elapsed() { return chrono::duration<double>(Clock::now() - T0).count(); }

Result runSA(uint64_t seed, double tEnd, bool verbose) {
  State st; st.init(seed);
  // greedy construction: mandatory first by due date, then optional
  vector<int> order;
  for (int p = 0; p < I.P; p++) order.push_back(p);
  shuffle(order.begin(), order.end(), st.rng);
  stable_sort(order.begin(), order.end(), [](int a, int b) { if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b]; if (I.mand[a]) return I.due[a] - I.rel[a] < I.due[b] - I.rel[b]; return false; });
  for (int p : order) st.greedyInsert(p);
  if (verbose) fprintf(stderr, "greedy cost %lld (check %lld) t=%.1f\n", st.cost, st.fullCost(), elapsed());
  Result best{st.cost, st.snapshot()};
  double tStartAll = elapsed();
  int CYC = getenv("CYC") ? atoi(getenv("CYC")) : 1;
  double tEndAll = tEnd;
  double tStart = tStartAll;
  tEnd = tStartAll + (tEndAll - tStartAll) / CYC;
  int cyc = 0;
  double T0t = getenv("T0") ? atof(getenv("T0")) : 60.0, T1t = getenv("T1") ? atof(getenv("T1")) : 0.3;
  double temp = T0t;
  long long it = 0;
  int P = I.P, D = I.D, S = I.S, NS = I.NS;
  int syncIdx = 1;
  vector<array<int, 3>> undo;
  vector<array<int, 4>> ejl;
  vector<int> reins;
  while (true) {
    if ((it & 255) == 0) {
      double el = elapsed();
      if (el >= tEnd) {
        {
          lock_guard<mutex> lk(gmx);
          if (best.cost < gBest) { gBest = best.cost; gSol = best.sol; writeSol(gSol, gOutF); }
        }
        cyc++;
        if (cyc >= CYC) break;
        tStart = el; tEnd = tStartAll + (tEndAll - tStartAll) * (cyc + 1) / CYC;
        if (cyc == CYC - 1) tEnd = tEndAll;
        T0t = getenv("T0R") ? atof(getenv("T0R")) : 15.0;
        syncIdx = 1;
        { lock_guard<mutex> lk(gmx); if (gBest < best.cost) { st.load(gSol); best.cost = st.cost; best.sol = gSol; } else { st.load(best.sol); } }
        continue;
      }
      double frac = (el - tStart) / max(1e-9, tEnd - tStart);
      temp = T0t * pow(T1t / T0t, frac);
      if (frac >= (double)syncIdx / NSYNC) {
        syncIdx++;
        lock_guard<mutex> lk(gmx);
        if (best.cost < gBest) { gBest = best.cost; gSol = best.sol; writeSol(gSol, gOutF); }
        else if (gBest < best.cost) { st.load(gSol); best.cost = st.cost; best.sol = gSol; if (verbose) fprintf(stderr, "thread loaded global best %lld\n", st.cost); }
      }
      if (verbose && (it & ((1 << 22) - 1)) == 0) fprintf(stderr, "it %lld t=%.1f T=%.2f cur %lld best %lld\n", it, el, temp, st.cost, best.cost);
    }
    it++;
    int mv = st.ri(100);
    long long delta = 0;
    if (mv < 45) {
      // patient move
      int p = st.ri(P);
      if (st.ad[p] < 0) {
        // try to insert
        int d = I.rel[p] + st.ri(I.due[p] - I.rel[p] + 1);
        int r = I.compatRooms[p][st.ri(I.compatRooms[p].size())];
        int t = st.pickOT(p, d);
        if (!st.feasible(p, d, r, t)) continue;
        delta = st.insertP(p, d, r, t);
        if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
        else st.removeP(p);
      } else {
        int od = st.ad[p], orr = st.room[p], ot = st.ot[p];
        int kind = st.ri(10);
        if (kind == 0 && !I.mand[p]) {
          delta = st.removeP(p);
          if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
          else st.insertP(p, od, orr, ot);
          goto check;
        }
        int d = od, r = orr, t = ot;
        if (kind <= 3) { r = I.compatRooms[p][st.ri(I.compatRooms[p].size())]; }
        else if (kind <= 5) { t = st.pickOT(p, od); }
        else if (kind <= 7) { int dd = od + (st.ri(2) ? 1 : -1) * (1 + st.ri(2)); if (dd < I.rel[p] || dd > I.due[p]) continue; d = dd; if (st.ri(2)) t = st.pickOT(p, d); }
        else { d = I.rel[p] + st.ri(I.due[p] - I.rel[p] + 1); r = I.compatRooms[p][st.ri(I.compatRooms[p].size())]; if (st.ri(2)) t = st.pickOT(p, d); }
        if (d == od && r == orr && t == ot) continue;
        delta = st.removeP(p);
        if (!st.feasible(p, d, r, t)) { st.insertP(p, od, orr, ot); continue; }
        delta += st.insertP(p, d, r, t);
        if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
        else { st.removeP(p); st.insertP(p, od, orr, ot); }
      }
    } else if (mv < 48) {
      // ejection insert of an unscheduled patient
      int p = st.ri(P);
      if (st.ad[p] >= 0) continue;
      int d = I.rel[p] + st.ri(I.due[p] - I.rel[p] + 1);
      int r = I.compatRooms[p][st.ri(I.compatRooms[p].size())];
      int t = st.pickOT(p, d);
      ejl.clear();
      bool allowM = st.ri(2);
      bool ok = st.eject(p, d, r, t, ejl, delta, 3, allowM);
      if (ok && st.feasible(p, d, r, t)) {
        delta += st.insertP(p, d, r, t);
        reins.clear();
        for (auto& e : ejl) {
          int q = e[0];
          if (!I.mand[q] && st.ri(2)) continue;
          for (int tr = 0; tr < 40; tr++) {
            int d2 = I.rel[q] + st.ri(I.due[q] - I.rel[q] + 1);
            int r2 = I.compatRooms[q][st.ri(I.compatRooms[q].size())];
            int t2 = st.pickOT(q, d2);
            if (st.feasible(q, d2, r2, t2)) { delta += st.insertP(q, d2, r2, t2); reins.push_back(q); break; }
          }
        }
        // try to reinsert ejected greedily at random positions
        if (delta <= 0 || st.rf() < exp(-delta / temp)) { st.cost += delta; goto check; }
        for (int q : reins) st.removeP(q);
        st.removeP(p);
      }
      for (int u = (int)ejl.size() - 1; u >= 0; u--) st.insertP(ejl[u][0], ejl[u][1], ejl[u][2], ejl[u][3]);
      continue;
    } else if (mv < 52) {
      // swap positions (day, ot, optionally room) of two patients of same surgeon
      int p = st.ri(P);
      if (st.ad[p] < 0) continue;
      int q = st.ri(P);
      if (st.ad[q] < 0 || q == p || I.surg[q] != I.surg[p] || st.ad[q] == st.ad[p]) continue;
      int pd = st.ad[p], pr = st.room[p], pt = st.ot[p], qd = st.ad[q], qr = st.room[q], qt = st.ot[q];
      bool xr = st.ri(2);
      int npr = xr ? qr : pr, nqr = xr ? pr : qr;
      delta = st.removeP(p) + st.removeP(q);
      if (!st.feasible(p, qd, npr, qt)) { st.insertP(q, qd, qr, qt); st.insertP(p, pd, pr, pt); continue; }
      delta += st.insertP(p, qd, npr, qt);
      if (!st.feasible(q, pd, nqr, pt)) { st.removeP(p); st.insertP(q, qd, qr, qt); st.insertP(p, pd, pr, pt); continue; }
      delta += st.insertP(q, pd, nqr, pt);
      if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
      else { st.removeP(p); st.removeP(q); st.insertP(q, qd, qr, qt); st.insertP(p, pd, pr, pt); }
    } else if (mv < 57) {
      // swap two scheduled patients' rooms (or days)
      int p = st.ri(P), q = st.ri(P);
      if (p == q || st.ad[p] < 0 || st.ad[q] < 0) continue;
      int pd = st.ad[p], pr = st.room[p], pt = st.ot[p], qd = st.ad[q], qr = st.room[q], qt = st.ot[q];
      if (pr == qr) continue;
      delta = st.removeP(p) + st.removeP(q);
      if (!st.feasible(p, pd, qr, pt)) { st.insertP(q, qd, qr, qt); st.insertP(p, pd, pr, pt); continue; }
      delta += st.insertP(p, pd, qr, pt);
      if (!st.feasible(q, qd, pr, qt)) { st.removeP(p); st.insertP(q, qd, qr, qt); st.insertP(p, pd, pr, pt); continue; }
      delta += st.insertP(q, qd, pr, qt);
      if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
      else { st.removeP(p); st.removeP(q); st.insertP(q, qd, qr, qt); st.insertP(p, pd, pr, pt); }
    } else if (mv < 67) {
      // targeted continuity: reuse a nurse already caring for patient p in another shift of p's stay
      int p = st.ri(I.P + I.O);
      if (st.ad[p] < 0) continue;
      int r = st.room[p], d0 = st.ad[p], e = min(D, d0 + I.los[p]);
      int nsh = (e - d0) * NS;
      int s1 = d0 * NS + st.ri(nsh), s2 = d0 * NS + st.ri(nsh);
      int n = st.rsn[r * S + s1];
      if (I.nmax[n][s2] < 0) continue;
      int n1 = st.rsn[r * S + s2];
      if (n1 == n) continue;
      delta = st.setNurse(r, s2, n);
      if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
      else st.setNurse(r, s2, n1);
    } else if (mv < 75) {
      // single nurse change
      int r = st.ri(I.R), s = st.ri(S);
      if (st.rdList[r * D + s / NS].empty()) continue;
      auto& wn = I.workingNurses[s];
      int n2 = wn[st.ri(wn.size())];
      int n1 = st.rsn[r * S + s];
      if (n1 == n2) continue;
      delta = st.setNurse(r, s, n2);
      if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
      else st.setNurse(r, s, n1);
    } else if (mv < 85) {
      // swap nurses between two rooms in same shift
      int s = st.ri(S);
      int r1 = st.ri(I.R), r2 = st.ri(I.R);
      if (r1 == r2) continue;
      int n1 = st.rsn[r1 * S + s], n2 = st.rsn[r2 * S + s];
      if (n1 == n2) continue;
      if (st.rdList[r1 * D + s / NS].empty() && st.rdList[r2 * D + s / NS].empty()) continue;
      delta = st.setNurse(r1, s, n2) + st.setNurse(r2, s, n1);
      if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
      else { st.setNurse(r2, s, n2); st.setNurse(r1, s, n1); }
    } else {
      // chain: assign nurse n to room r over consecutive days of same shift type
      int r = st.ri(I.R), s = st.ri(S);
      int d0 = s / NS, k = s % NS;
      if (st.rdList[r * D + d0].empty()) continue;
      auto& wn = I.workingNurses[s];
      int n = wn[st.ri(wn.size())];
      int len = 2 + st.ri(6);
      int dstart = d0 - st.ri(len);
      undo.clear();
      for (int d = max(0, dstart); d < min(D, dstart + len); d++) {
        int ss = d * NS + k;
        if (I.nmax[n][ss] < 0) continue;
        int o = st.rsn[r * S + ss];
        if (o == n) continue;
        undo.push_back({ss, o, 0});
        delta += st.setNurse(r, ss, n);
      }
      if (undo.empty()) continue;
      if (delta <= 0 || st.rf() < exp(-delta / temp)) st.cost += delta;
      else for (int u = (int)undo.size() - 1; u >= 0; u--) st.setNurse(r, undo[u][0], undo[u][1]);
    }
  check:
    if (st.cost < best.cost) { best.cost = st.cost; best.sol = st.snapshot(); }
  }
  if (verbose) fprintf(stderr, "end it %lld cur %lld (check %lld) best %lld\n", it, st.cost, st.fullCost(), best.cost);
  return best;
}

int main(int argc, char** argv) {
  T0 = Clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  string inF = argv[1], outF = argv[2];
  double tl = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  readInst(inF);
  double tEnd = max(0.5, tl - max(1.5, 0.01 * tl));
  gOutF = outF;
  int NT = 4;
  vector<Result> res(NT);
  vector<thread> th;
  for (int k = 0; k < NT; k++) th.emplace_back([&, k]() { res[k] = runSA(seed * 1000 + k * 7919 + 1, tEnd, k == 0); });
  for (auto& t : th) t.join();
  int bi = 0; for (int k = 1; k < NT; k++) if (res[k].cost < res[bi].cost) bi = k;
  fprintf(stderr, "best cost %lld\n", res[bi].cost);
  writeSol(res[bi].sol, outF);
  return 0;
}
