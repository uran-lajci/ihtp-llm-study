// IHTP solver: simulated annealing over patients + nurse assignments, 4 parallel threads
#include <bits/stdc++.h>
#include <barrier>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

struct Inst {
  int D, SH, NS, A, P, O, N, R, T, U;
  vector<string> shiftNames, ageNames;
  int wAge, wSk, wCont, wEx, wOpen, wTr, wDel, wUns;
  // patients (0..P-1) + occupants (P..P+O-1)
  vector<string> pid; vector<int> gender, age, los; vector<vector<int>> wl, sk;
  vector<int> mand, rel, last, dur, surg; vector<vector<char>> incompat;
  vector<int> occRoom;
  vector<string> rid; vector<int> cap;
  vector<string> nid; vector<int> nskill; vector<vector<int>> maxload; // [n][s] -1 not working
  vector<vector<int>> nursesIn; // per shift
  vector<string> tid; vector<vector<int>> otAvail; // [t][d]
  vector<string> uid; vector<vector<int>> surMax; // [u][d]
  vector<vector<int>> compatRooms; // per patient
  vector<char> dayOK;
};
Inst I;

void readInst(const string& fn) {
  ifstream is(fn); json j; is >> j;
  I.D = j["days"]; I.SH = j["shift_types"].size(); I.NS = I.D * I.SH;
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  for (auto& s : j["age_groups"]) I.ageNames.push_back(s);
  I.A = I.ageNames.size();
  auto& w = j["weights"];
  I.wAge = w["room_mixed_age"]; I.wSk = w["room_nurse_skill"]; I.wCont = w["continuity_of_care"];
  I.wEx = w["nurse_eccessive_workload"]; I.wOpen = w["open_operating_theater"]; I.wTr = w["surgeon_transfer"];
  I.wDel = w["patient_delay"]; I.wUns = w["unscheduled_optional"];
  map<string,int> roomIdx, surIdx, ageIdx;
  for (int a = 0; a < I.A; a++) ageIdx[I.ageNames[a]] = a;
  for (auto& r : j["rooms"]) { roomIdx[r["id"]] = I.rid.size(); I.rid.push_back(r["id"]); I.cap.push_back(r["capacity"]); }
  I.R = I.rid.size();
  for (auto& u : j["surgeons"]) { surIdx[u["id"]] = I.uid.size(); I.uid.push_back(u["id"]); I.surMax.push_back(u["max_surgery_time"].get<vector<int>>()); }
  I.U = I.uid.size();
  for (auto& t : j["operating_theaters"]) { I.tid.push_back(t["id"]); I.otAvail.push_back(t["availability"].get<vector<int>>()); }
  I.T = I.tid.size();
  I.P = j["patients"].size(); I.O = j["occupants"].size();
  for (auto& p : j["patients"]) {
    I.pid.push_back(p["id"]); I.gender.push_back(p["gender"] == "A" ? 0 : 1); I.age.push_back(ageIdx[p["age_group"]]);
    I.los.push_back(p["length_of_stay"]); I.wl.push_back(p["workload_produced"].get<vector<int>>());
    I.sk.push_back(p["skill_level_required"].get<vector<int>>());
    bool m = p["mandatory"]; I.mand.push_back(m); I.rel.push_back(p["surgery_release_day"]);
    I.last.push_back(m ? (int)p["surgery_due_day"] : I.D - 1);
    I.dur.push_back(p["surgery_duration"]); I.surg.push_back(surIdx[p["surgeon_id"]]);
    vector<char> inc(I.R, 0); for (auto& r : p["incompatible_room_ids"]) inc[roomIdx[r]] = 1;
    I.incompat.push_back(inc);
    I.occRoom.push_back(-1);
  }
  for (auto& p : j["occupants"]) {
    I.pid.push_back(p["id"]); I.gender.push_back(p["gender"] == "A" ? 0 : 1); I.age.push_back(ageIdx[p["age_group"]]);
    I.los.push_back(p["length_of_stay"]); I.wl.push_back(p["workload_produced"].get<vector<int>>());
    I.sk.push_back(p["skill_level_required"].get<vector<int>>());
    I.mand.push_back(1); I.rel.push_back(0); I.last.push_back(0); I.dur.push_back(0); I.surg.push_back(-1);
    I.incompat.push_back(vector<char>(I.R, 0)); I.occRoom.push_back(roomIdx[p["room_id"]]);
  }
  map<string,int> shIdx; for (int k = 0; k < I.SH; k++) shIdx[I.shiftNames[k]] = k;
  I.nursesIn.assign(I.NS, {});
  for (auto& n : j["nurses"]) {
    int ni = I.nid.size(); I.nid.push_back(n["id"]); I.nskill.push_back(n["skill_level"]);
    vector<int> ml(I.NS, -1);
    for (auto& ws : n["working_shifts"]) { int s = (int)ws["day"] * I.SH + shIdx[ws["shift"]]; ml[s] = ws["max_load"]; I.nursesIn[s].push_back(ni); }
    I.maxload.push_back(ml);
  }
  I.N = I.nid.size();
  I.dayOK.assign(I.D, 1);
  for (int s = 0; s < I.NS; s++) if (I.nursesIn[s].empty()) I.dayOK[s / I.SH] = 0;
  I.compatRooms.resize(I.P);
  for (int p = 0; p < I.P; p++) for (int r = 0; r < I.R; r++) if (!I.incompat[p][r]) I.compatRooms[p].push_back(r);
}

static inline double nowSec() {
  static auto t0 = chrono::steady_clock::now();
  return chrono::duration<double>(chrono::steady_clock::now() - t0).count();
}

struct Sol { vector<int> adm, room, ot; vector<int> rsn; long long cost; };

struct State {
  int D, SH, NS, A, P, O, N, R, T, U, PT;
  vector<int> adm, room, ot;
  vector<int> rsn; // r*NS+s
  vector<int> rcnt, gcnt, acnt; // rcnt[r*D+d], gcnt[(r*D+d)*2+g], acnt[(r*D+d)*A+a]
  vector<vector<int>> rlist; // r*D+d
  vector<int> load; // n*NS+s
  vector<int> pcnt; // i*N+n
  vector<int> otLoad, surLoad, sot, sdist; // otLoad[t*D+d], surLoad[u*D+d], sot[(u*D+d)*T+t], sdist[u*D+d]
  long long cost = 0;
  int unschedMand = 0;
  static const long long BIGM = 100000;
  mt19937_64 rng;

  void init(uint64_t seed) {
    rng.seed(seed);
    D = I.D; SH = I.SH; NS = I.NS; A = I.A; P = I.P; O = I.O; N = I.N; R = I.R; T = I.T; U = I.U; PT = P + O;
    adm.assign(PT, -1); room.assign(PT, -1); ot.assign(PT, -1);
    rsn.assign(R * NS, -1);
    rcnt.assign(R * D, 0); gcnt.assign(R * D * 2, 0); acnt.assign(R * D * A, 0); rlist.assign(R * D, {});
    load.assign(N * NS, 0); pcnt.assign(PT * N, 0);
    otLoad.assign(T * D, 0); surLoad.assign(U * D, 0); sot.assign(U * D * T, 0); sdist.assign(U * D, 0);
    cost = 0;
    // nurses: random working nurse per room-shift
    for (int s = 0; s < NS; s++) for (int r = 0; r < R; r++) {
      auto& v = I.nursesIn[s];
      rsn[r * NS + s] = v.empty() ? -1 : v[rng() % v.size()];
    }
    for (int p = 0; p < P; p++) { if (I.mand[p]) { cost += BIGM; unschedMand++; } else cost += I.wUns; }
    for (int o = P; o < PT; o++) add(o, 0, I.occRoom[o], -1);
    bySurg.assign(U, {}); for (int p = 0; p < P; p++) bySurg[I.surg[p]].push_back(p);
  }
  inline int ageCost(int rd) const {
    int mn = -1, mx = -1; const int* a = &acnt[rd * A];
    for (int k = 0; k < A; k++) if (a[k]) { if (mn < 0) mn = k; mx = k; }
    return mn < 0 ? 0 : mx - mn;
  }
  inline int exc(int n, int s, int l) const { int m = I.maxload[n][s]; return l > m ? l - m : 0; }
  bool feasible(int p, int d, int r, int t) const {
    if (I.incompat[p][r]) return false;
    if (d < I.rel[p] || d > I.last[p]) return false;
    if (otLoad[t * D + d] + I.dur[p] > I.otAvail[t][d]) return false;
    int u = I.surg[p];
    if (surLoad[u * D + d] + I.dur[p] > I.surMax[u][d]) return false;
    int g = I.gender[p], e = min(D, d + I.los[p]);
    for (int dd = d; dd < e; dd++) {
      int rd = r * D + dd;
      if (!I.dayOK[dd]) return false;
      if (rcnt[rd] >= I.cap[r]) return false;
      if (gcnt[rd * 2 + 1 - g] > 0) return false;
    }
    return true;
  }
  void add(int i, int d, int r, int t) {
    adm[i] = d; room[i] = r; ot[i] = t;
    int e = min(D, d + I.los[i]); int g = I.gender[i], a = I.age[i];
    const auto& W = I.wl[i]; const auto& SK = I.sk[i];
    long long c = 0;
    for (int dd = d; dd < e; dd++) {
      int rd = r * D + dd;
      int b = ageCost(rd);
      rcnt[rd]++; gcnt[rd * 2 + g]++; acnt[rd * A + a]++; rlist[rd].push_back(i);
      c += (long long)I.wAge * (ageCost(rd) - b);
      for (int k = 0; k < SH; k++) {
        int s = dd * SH + k, s1 = s - d * SH; int n = rsn[r * NS + s];
        if (n < 0) continue;
        int df = SK[s1] - I.nskill[n]; if (df > 0) c += I.wSk * df;
        int& L = load[n * NS + s]; int o = exc(n, s, L); L += W[s1]; c += I.wEx * (exc(n, s, L) - o);
        if (pcnt[i * N + n]++ == 0) c += I.wCont;
      }
    }
    if (i < P) {
      int ol = otLoad[t * D + d]; if (ol == 0) c += I.wOpen; otLoad[t * D + d] = ol + I.dur[i];
      int u = I.surg[i]; surLoad[u * D + d] += I.dur[i];
      if (sot[(u * D + d) * T + t]++ == 0) { if (sdist[u * D + d]++ >= 1) c += I.wTr; }
      c += (long long)I.wDel * (d - I.rel[i]);
      if (I.mand[i]) { c -= BIGM; unschedMand--; } else c -= I.wUns;
    }
    cost += c;
  }
  void remove(int i) {
    int d = adm[i], r = room[i], t = ot[i];
    int e = min(D, d + I.los[i]); int g = I.gender[i], a = I.age[i];
    const auto& W = I.wl[i]; const auto& SK = I.sk[i];
    long long c = 0;
    for (int dd = d; dd < e; dd++) {
      int rd = r * D + dd;
      int b = ageCost(rd);
      rcnt[rd]--; gcnt[rd * 2 + g]--; acnt[rd * A + a]--;
      auto& L0 = rlist[rd]; for (size_t q = 0; q < L0.size(); q++) if (L0[q] == i) { L0[q] = L0.back(); L0.pop_back(); break; }
      c += (long long)I.wAge * (ageCost(rd) - b);
      for (int k = 0; k < SH; k++) {
        int s = dd * SH + k, s1 = s - d * SH; int n = rsn[r * NS + s];
        if (n < 0) continue;
        int df = SK[s1] - I.nskill[n]; if (df > 0) c -= I.wSk * df;
        int& L = load[n * NS + s]; int o = exc(n, s, L); L -= W[s1]; c += I.wEx * (exc(n, s, L) - o);
        if (--pcnt[i * N + n] == 0) c -= I.wCont;
      }
    }
    if (i < P) {
      otLoad[t * D + d] -= I.dur[i]; if (otLoad[t * D + d] == 0) c -= I.wOpen;
      int u = I.surg[i]; surLoad[u * D + d] -= I.dur[i];
      if (--sot[(u * D + d) * T + t] == 0) { if (--sdist[u * D + d] >= 1) c -= I.wTr; }
      c -= (long long)I.wDel * (d - I.rel[i]);
      if (I.mand[i]) { c += BIGM; unschedMand++; } else c += I.wUns;
    }
    adm[i] = -1; room[i] = -1; ot[i] = -1;
    cost += c;
  }
  void setNurse(int r, int s, int n2) {
    int n1 = rsn[r * NS + s]; if (n1 == n2) return;
    int d = s / SH; long long c = 0; int Wt = 0;
    for (int i : rlist[r * D + d]) {
      int s1 = s - adm[i] * SH; Wt += I.wl[i][s1];
      int req = I.sk[i][s1];
      int d1 = req - I.nskill[n1], d2 = req - I.nskill[n2];
      c += I.wSk * ((d2 > 0 ? d2 : 0) - (d1 > 0 ? d1 : 0));
      if (--pcnt[i * N + n1] == 0) c -= I.wCont;
      if (pcnt[i * N + n2]++ == 0) c += I.wCont;
    }
    if (Wt) {
      int& L1 = load[n1 * NS + s]; int o1 = exc(n1, s, L1); L1 -= Wt; c += I.wEx * (exc(n1, s, L1) - o1);
      int& L2 = load[n2 * NS + s]; int o2 = exc(n2, s, L2); L2 += Wt; c += I.wEx * (exc(n2, s, L2) - o2);
    }
    rsn[r * NS + s] = n2;
    cost += c;
  }
  void loadSol(const Sol& s) {
    uint64_t keep = rng();
    init(keep);
    // init assigned random nurses and occupants; reset and rebuild
    adm.assign(PT, -1); room.assign(PT, -1); ot.assign(PT, -1);
    rcnt.assign(R * D, 0); gcnt.assign(R * D * 2, 0); acnt.assign(R * D * A, 0); rlist.assign(R * D, {});
    load.assign(N * NS, 0); pcnt.assign(PT * N, 0);
    otLoad.assign(T * D, 0); surLoad.assign(U * D, 0); sot.assign(U * D * T, 0); sdist.assign(U * D, 0);
    cost = 0; unschedMand = 0;
    rsn = s.rsn;
    for (int p = 0; p < P; p++) { if (I.mand[p]) { cost += BIGM; unschedMand++; } else cost += I.wUns; }
    for (int o = P; o < PT; o++) add(o, 0, I.occRoom[o], -1);
    for (int p = 0; p < P; p++) if (s.adm[p] >= 0) add(p, s.adm[p], s.room[p], s.ot[p]);
  }
  Sol snapshot() const { return Sol{adm, room, ot, rsn, cost}; }

  // ---------- SA ----------
  double T0 = 300, T1 = 0.5;
  Sol best; bool haveBest = false;
  long long iters = 0;
  int pm[4] = {40, 48, 54, 60};
  inline double urand() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }
  inline bool accept(long long delta, double temp) {
    if (delta <= 0) return true;
    return urand() < exp(-delta / temp);
  }
  void maybeBest() {
    if (unschedMand == 0 && (!haveBest || cost < best.cost)) { best = snapshot(); haveBest = true; }
  }
  int pickOT(int p, int d) {
    int u = I.surg[p];
    if (sdist[u * D + d] > 0 && (rng() % 4) != 0) {
      for (int t = 0; t < T; t++) if (sot[(u * D + d) * T + t] > 0 && (rng() % 2 == 0 || true)) { 
        // choose randomly among used
        int cnt = sdist[u * D + d], k = rng() % cnt;
        for (int t2 = 0; t2 < T; t2++) if (sot[(u * D + d) * T + t2] > 0) { if (k-- == 0) return t2; }
      }
    }
    if (rng() % 2) { // prefer open OT
      int k = rng() % T;
      for (int q = 0; q < T; q++) { int t = (k + q) % T; if (otLoad[t * D + d] > 0) return t; }
    }
    return rng() % T;
  }
  inline int pickDay(int p) {
    int range = I.last[p] - I.rel[p] + 1;
    if (rng() % 2) return I.rel[p] + rng() % range;
    int w = min(range, 1 + (int)(rng() % 8));
    return I.rel[p] + rng() % w;
  }
  bool movePatient(double temp) {
    int p = rng() % P;
    long long old = cost;
    int od = adm[p], orr = room[p], oot = ot[p];
    int typ = rng() % 10;
    if (od < 0) {
      if (unschedMand > 0 && !I.mand[p]) return false;
      int d = pickDay(p);
      auto& cr = I.compatRooms[p]; int r = cr[rng() % cr.size()];
      int t = pickOT(p, d);
      if (!feasible(p, d, r, t)) return false;
      add(p, d, r, t);
      if (accept(cost - old, temp)) return true;
      remove(p); return false;
    }
    if (typ == 0 && !I.mand[p]) {
      remove(p);
      if (accept(cost - old, temp)) return true;
      add(p, od, orr, oot); return false;
    }
    int d = od, r = orr, t = oot;
    if (typ <= 3) { auto& cr = I.compatRooms[p]; r = cr[rng() % cr.size()]; }
    else if (typ <= 5) { int dd = (rng() % 2) ? 1 : -1; d = od + dd; if (d < I.rel[p] || d > I.last[p]) return false; if (rng()%2) t = pickOT(p, d); }
    else if (typ <= 6) { t = pickOT(p, d); }
    else { d = pickDay(p); t = pickOT(p, d); if (rng() % 2) { auto& cr = I.compatRooms[p]; r = cr[rng() % cr.size()]; } }
    if (d == od && r == orr && t == oot) return false;
    remove(p);
    if (!feasible(p, d, r, t)) { add(p, od, orr, oot); return false; }
    add(p, d, r, t);
    if (accept(cost - old, temp)) return true;
    remove(p); add(p, od, orr, oot); return false;
  }
  bool swapPatients(double temp) {
    // swap rooms of two scheduled patients
    int p = rng() % P, q = rng() % P;
    if (p == q || adm[p] < 0 || adm[q] < 0 || room[p] == room[q]) return false;
    long long old = cost;
    int dp = adm[p], rp = room[p], tp = ot[p], dq = adm[q], rq = room[q], tq = ot[q];
    remove(p); remove(q);
    if (!feasible(p, dp, rq, tp)) { add(q, dq, rq, tq); add(p, dp, rp, tp); return false; }
    add(p, dp, rq, tp);
    if (!feasible(q, dq, rp, tq)) { remove(p); add(q, dq, rq, tq); add(p, dp, rp, tp); return false; }
    add(q, dq, rp, tq);
    if (accept(cost - old, temp)) return true;
    remove(p); remove(q); add(q, dq, rq, tq); add(p, dp, rp, tp); return false;
  }
  vector<vector<int>> bySurg;
  bool replaceMove(double temp) {
    int p = rng() % P; if (adm[p] >= 0) return false;
    if (unschedMand > 0 && !I.mand[p]) return false;
    auto& L = bySurg[I.surg[p]]; int q = L[rng() % L.size()];
    if (q == p || adm[q] < 0 || I.mand[q]) return false;
    long long old = cost;
    int dq = adm[q], rq = room[q], tq = ot[q];
    int d = dq; if (d < I.rel[p] || d > I.last[p] || rng() % 4 == 0) d = pickDay(p);
    int r = rq; if (I.incompat[p][r] || rng() % 3 == 0) { auto& cr = I.compatRooms[p]; r = cr[rng() % cr.size()]; }
    int t = (d == dq) ? tq : pickOT(p, d);
    remove(q);
    if (!feasible(p, d, r, t)) { add(q, dq, rq, tq); return false; }
    add(p, d, r, t);
    if (accept(cost - old, temp)) return true;
    remove(p); add(q, dq, rq, tq); return false;
  }
  bool swapDays(double temp) {
    int p = rng() % P; if (adm[p] < 0) return false;
    auto& L = bySurg[I.surg[p]]; int q = L[rng() % L.size()];
    if (q == p || adm[q] < 0 || adm[q] == adm[p]) return false;
    long long old = cost;
    int dp = adm[p], rp = room[p], tp = ot[p], dq = adm[q], rq = room[q], tq = ot[q];
    if (dq < I.rel[p] || dq > I.last[p] || dp < I.rel[q] || dp > I.last[q]) return false;
    int nrp = rp, nrq = rq; if (rng() % 2) { nrp = rq; nrq = rp; }
    remove(p); remove(q);
    if (!feasible(p, dq, nrp, tq)) { add(q, dq, rq, tq); add(p, dp, rp, tp); return false; }
    add(p, dq, nrp, tq);
    if (!feasible(q, dp, nrq, tp)) { remove(p); add(q, dq, rq, tq); add(p, dp, rp, tp); return false; }
    add(q, dp, nrq, tp);
    if (accept(cost - old, temp)) return true;
    remove(p); remove(q); add(q, dq, rq, tq); add(p, dp, rp, tp); return false;
  }
  bool moveNurse(double temp) {
    int r = rng() % R, s = rng() % NS;
    auto& v = I.nursesIn[s]; if (v.size() < 2) return false;
    int d = s / SH;
    if (rcnt[r * D + d] == 0) return false;
    long long old = cost;
    int n1 = rsn[r * NS + s];
    int typ = rng() % 4;
    if (typ == 3) {
      int r2 = rng() % R; if (r2 == r) return false;
      int len = 1 + rng() % 7;
      int sa = s - (int)(rng() % (len * SH)); if (sa < 0) sa = 0;
      int se = min(NS, sa + len * SH);
      for (int s2 = sa; s2 < se; s2++) { int a = rsn[r * NS + s2], b = rsn[r2 * NS + s2]; if (a != b) { setNurse(r, s2, b); setNurse(r2, s2, a); } }
      if (accept(cost - old, temp)) return true;
      for (int s2 = sa; s2 < se; s2++) { int a = rsn[r * NS + s2], b = rsn[r2 * NS + s2]; if (a != b) { setNurse(r, s2, b); setNurse(r2, s2, a); } }
      return false;
    }
    if (typ == 0) {
      int n2 = v[rng() % v.size()]; if (n2 == n1) return false;
      setNurse(r, s, n2);
      if (accept(cost - old, temp)) return true;
      setNurse(r, s, n1); return false;
    } else if (typ == 1) {
      int r2 = rng() % R; int n2 = rsn[r2 * NS + s]; if (n2 == n1) return false;
      setNurse(r, s, n2); setNurse(r2, s, n1);
      if (accept(cost - old, temp)) return true;
      setNurse(r2, s, n2); setNurse(r, s, n1); return false;
    } else {
      // assign nurse n2 to room r for a block of shifts where n2 works
      int n2 = v[rng() % v.size()];
      int len = 1 + rng() % 7;
      int sa = s - (rng() % 2 ? (int)(rng() % (len * SH)) : 0); if (sa < 0) sa = 0;
      int se = min(NS, sa + len * SH);
      static thread_local vector<pair<int,int>> ch; ch.clear();
      for (int s2 = sa; s2 < se; s2++) if (I.maxload[n2][s2] >= 0 && rsn[r * NS + s2] != n2) { ch.push_back({s2, rsn[r * NS + s2]}); setNurse(r, s2, n2); }
      if (ch.empty()) return false;
      if (accept(cost - old, temp)) return true;
      for (int k = (int)ch.size() - 1; k >= 0; k--) setNurse(r, ch[k].first, ch[k].second);
      return false;
    }
  }
  void greedyMand() {
    vector<int> ord; for (int p = 0; p < P; p++) if (I.mand[p]) ord.push_back(p);
    shuffle(ord.begin(), ord.end(), rng);
    stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return I.last[a] - I.rel[a] < I.last[b] - I.rel[b]; });
    for (int p : ord) {
      long long bc = LLONG_MAX; int bd = -1, br = -1, bt = -1;
      for (int d = I.rel[p]; d <= I.last[p]; d++) for (int r : I.compatRooms[p]) for (int t = 0; t < T; t++) {
        if (!feasible(p, d, r, t)) continue;
        long long old = cost; add(p, d, r, t); long long c = cost - old; remove(p);
        if (c < bc) { bc = c; bd = d; br = r; bt = t; }
      }
      if (bd >= 0) add(p, bd, br, bt);
    }
  }
  std::function<void(State&)> syncFn; vector<double> syncAt;
  void run(double tEnd) {
    greedyMand();
    maybeBest();
    double tStart = nowSec();
    double temp = T0;
    size_t nextSync = 0;
    while (true) {
      if ((iters & 1023) == 0) {
        double now = nowSec();
        if (now >= tEnd) break;
        double f = (now - tStart) / max(1e-9, tEnd - tStart);
        if (nextSync < syncAt.size() && f >= syncAt[nextSync]) { nextSync++; if (syncFn) syncFn(*this); }
        temp = T0 * pow(T1 / T0, f);
      }
      iters++;
      int m = rng() % 100;
      bool acc;
      if (m < pm[0]) acc = movePatient(temp);
      else if (m < pm[1]) acc = swapPatients(temp);
      else if (m < pm[2]) acc = replaceMove(temp);
      else if (m < pm[3]) acc = swapDays(temp);
      else acc = moveNurse(temp);
      if (acc && cost < (haveBest ? best.cost : LLONG_MAX)) maybeBest();
    }
    while (nextSync < syncAt.size()) { nextSync++; if (syncFn) syncFn(*this); }
  }
};

void writeSol(const Sol& b, const string& fn) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json jp; jp["id"] = I.pid[p];
    if (b.adm[p] < 0) jp["admission_day"] = "none";
    else { jp["admission_day"] = b.adm[p]; jp["room"] = I.rid[b.room[p]]; jp["operating_theater"] = I.tid[b.ot[p]]; }
    j["patients"].push_back(jp);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json jn; jn["id"] = I.nid[n]; jn["assignments"] = json::array();
    for (int s = 0; s < I.NS; s++) if (I.maxload[n][s] >= 0) {
      json ja; ja["day"] = s / I.SH; ja["shift"] = I.shiftNames[s % I.SH]; ja["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (b.rsn[r * I.NS + s] == n) ja["rooms"].push_back(I.rid[r]);
      jn["assignments"].push_back(ja);
    }
    j["nurses"].push_back(jn);
  }
  ofstream os(fn); os << j.dump(1) << endl;
}

int main(int argc, char** argv) {
  nowSec();
  if (argc < 5) { cerr << "usage: ihtp inst sol time seed\n"; return 1; }
  string inF = argv[1], outF = argv[2]; double tl = atof(argv[3]); uint64_t seed = atoll(argv[4]);
  readInst(inF);
  double tEnd = tl < 20 ? tl * 0.85 : tl - max(1.5, 0.015 * tl);
  int NT = getenv("NT") ? atoi(getenv("NT")) : 4;
  vector<State> st(NT);
  vector<thread> th;
  std::barrier bar(NT);
  mutex mu; Sol gbest; bool gHave = false;
  auto syncFn = [&](State& s) {
    { lock_guard<mutex> lk(mu); if (s.haveBest && (!gHave || s.best.cost < gbest.cost)) { gbest = s.best; gHave = true; } }
    bar.arrive_and_wait();
    Sol g; bool h;
    { lock_guard<mutex> lk(mu); g = gbest; h = gHave; }
    if (h && (!s.haveBest || g.cost < s.best.cost)) { s.loadSol(g); if (s.cost != g.cost) cerr << "LOAD MISMATCH " << s.cost << " " << g.cost << endl; s.best = g; s.haveBest = true; }
    bar.arrive_and_wait();
  };
  bool doSync = !getenv("NOSYNC");
  for (int k = 0; k < NT; k++) th.emplace_back([&, k] { st[k].init(seed * 7919 + k * 104729 + 1); if (getenv("T0")) st[k].T0 = atof(getenv("T0")); if (getenv("T1")) st[k].T1 = atof(getenv("T1")); if (getenv("NF")) { double sc = (100 - atof(getenv("NF"))) / 52.0; int b[4] = {35, 42, 47, 52}; for (int q = 0; q < 4; q++) st[k].pm[q] = (int)(b[q] * sc); } if (doSync) { st[k].syncFn = syncFn; st[k].syncAt = {0.4, 0.6, 0.75, 0.9}; } st[k].run(tEnd); });
  for (auto& t : th) t.join();
  int bi = -1;
  for (int k = 0; k < NT; k++) {
    cerr << "thread " << k << " iters " << st[k].iters << " best " << (st[k].haveBest ? st[k].best.cost : -1) << " cur " << st[k].cost << "\n";
    if (st[k].haveBest && (bi < 0 || st[k].best.cost < st[bi].best.cost)) bi = k;
  }
  if (bi < 0) { cerr << "no feasible solution\n"; Sol b = st[0].snapshot(); writeSol(b, outF); return 0; }
  cout << "best cost " << st[bi].best.cost << "\n";
  writeSol(st[bi].best, outF);
}
