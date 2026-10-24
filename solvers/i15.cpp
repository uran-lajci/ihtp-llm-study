#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

// ---------------- Instance ----------------
struct Inst {
  int D, S, SPD, G, R, T, U, N, P, O, PT; // PT = P + O
  vector<string> shiftNames, ageNames;
  ll w[8];
  // patients 0..P-1, occupants P..PT-1
  vector<string> pid; vector<int> mand, gender, age, los, rel, last, dur, surg, fixedRoom;
  vector<vector<int>> wl, sk; // per relative shift
  vector<vector<char>> incompat; // [p][r]
  vector<vector<int>> surgMax; // [u][d]
  vector<vector<int>> otAvail; // [t][d]
  vector<int> cap; vector<string> rid, tid, uid, nid;
  vector<int> nskill; vector<vector<int>> nmax; // [n][s] -1 if not working
  vector<vector<int>> shiftNurses; // [s] -> nurses
  vector<vector<int>> compatRooms; // [p]
};
Inst I;

void readInst(const string& fn) {
  ifstream is(fn); json j; is >> j;
  I.D = j["days"]; I.SPD = j["shift_types"].size(); I.S = I.D * I.SPD;
  for (auto& x : j["shift_types"]) I.shiftNames.push_back(x);
  for (auto& x : j["age_groups"]) I.ageNames.push_back(x);
  I.G = I.ageNames.size();
  auto& W = j["weights"];
  I.w[0] = W["room_mixed_age"]; I.w[1] = W["room_nurse_skill"]; I.w[2] = W["continuity_of_care"];
  I.w[3] = W["nurse_eccessive_workload"]; I.w[4] = W["open_operating_theater"]; I.w[5] = W["surgeon_transfer"];
  I.w[6] = W["patient_delay"]; I.w[7] = W["unscheduled_optional"];
  if (getenv("ZN")) { I.w[0]=I.w[1]=I.w[2]=I.w[3]=0; }
  map<string,int> rmap, umap, ageMap, shMap;
  for (int g = 0; g < I.G; g++) ageMap[I.ageNames[g]] = g;
  for (int i = 0; i < I.SPD; i++) shMap[I.shiftNames[i]] = i;
  I.R = j["rooms"].size();
  for (int r = 0; r < I.R; r++) { I.rid.push_back(j["rooms"][r]["id"]); I.cap.push_back(j["rooms"][r]["capacity"]); rmap[I.rid[r]] = r; }
  I.T = j["operating_theaters"].size();
  for (auto& t : j["operating_theaters"]) { I.tid.push_back(t["id"]); I.otAvail.push_back(t["availability"].get<vector<int>>()); }
  I.U = j["surgeons"].size();
  for (int u = 0; u < I.U; u++) { auto& s = j["surgeons"][u]; I.uid.push_back(s["id"]); umap[I.uid[u]] = u; I.surgMax.push_back(s["max_surgery_time"].get<vector<int>>()); }
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.PT = I.P + I.O;
  auto addCommon = [&](json& p) {
    I.pid.push_back(p["id"]); I.gender.push_back(p["gender"] == "A" ? 0 : 1);
    I.age.push_back(ageMap[p["age_group"]]); I.los.push_back(p["length_of_stay"]);
    I.wl.push_back(p["workload_produced"].get<vector<int>>()); I.sk.push_back(p["skill_level_required"].get<vector<int>>());
  };
  for (auto& p : j["patients"]) {
    addCommon(p);
    bool m = p["mandatory"]; I.mand.push_back(m);
    I.rel.push_back(p["surgery_release_day"]);
    I.last.push_back(m ? (int)p["surgery_due_day"] : I.D - 1);
    I.dur.push_back(p["surgery_duration"]); I.surg.push_back(umap[p["surgeon_id"]]);
    vector<char> inc(I.R, 0);
    for (auto& r : p["incompatible_room_ids"]) inc[rmap[r]] = 1;
    I.incompat.push_back(inc); I.fixedRoom.push_back(-1);
  }
  for (auto& p : j["occupants"]) {
    addCommon(p); I.mand.push_back(1); I.rel.push_back(0); I.last.push_back(0); I.dur.push_back(0); I.surg.push_back(0);
    I.incompat.push_back(vector<char>(I.R, 0)); I.fixedRoom.push_back(rmap[p["room_id"]]);
  }
  I.N = j["nurses"].size();
  I.nmax.assign(I.N, vector<int>(I.S, -1)); I.shiftNurses.assign(I.S, {});
  for (int n = 0; n < I.N; n++) {
    auto& x = j["nurses"][n]; I.nid.push_back(x["id"]); I.nskill.push_back(x["skill_level"]);
    for (auto& ws : x["working_shifts"]) { int s = (int)ws["day"] * I.SPD + shMap[ws["shift"]]; I.nmax[n][s] = ws["max_load"]; I.shiftNurses[s].push_back(n); }
  }
  I.compatRooms.resize(I.P);
  for (int p = 0; p < I.P; p++) for (int r = 0; r < I.R; r++) if (!I.incompat[p][r]) I.compatRooms[p].push_back(r);
}

// ---------------- State ----------------
struct State {
  ll H; // hard weight
  ll soft = 0, hard = 0;
  vector<int> adm, room, ot; // per patient (PT)
  vector<vector<int>> otLoad, otCnt; // [t][d]
  vector<vector<int>> sLoad; vector<vector<vector<int>>> sOtCnt; vector<vector<int>> sDistinct; // [u][d]
  vector<vector<int>> rCnt, rA, rB; vector<vector<array<int,4>>> rAge; // [r][d]
  vector<vector<vector<int>>> rPat; // [r][d] list
  vector<vector<int>> rn; // room-shift nurse [r][s]
  vector<vector<int>> nLoad; // [n][s]
  vector<vector<int>> pcnt; vector<int> pdist; // [p][n]

  // component costs: return pair(soft, hard)
  inline void otCost(int t, int d, ll& so, ll& ha) const {
    int ov = otLoad[t][d] - I.otAvail[t][d]; if (ov > 0) ha += ov;
    if (otCnt[t][d] > 0) so += I.w[4];
  }
  inline void sCost(int u, int d, ll& so, ll& ha) const {
    int ov = sLoad[u][d] - I.surgMax[u][d]; if (ov > 0) ha += ov;
    if (sDistinct[u][d] > 1) so += I.w[5] * (sDistinct[u][d] - 1);
  }
  inline void rCost(int r, int d, ll& so, ll& ha) const {
    int c = rCnt[r][d]; if (c > I.cap[r]) ha += c - I.cap[r];
    ha += min(rA[r][d], rB[r][d]);
    if (c > 0) {
      int mn = -1, mx = -1; auto& a = rAge[r][d];
      for (int g = 0; g < I.G; g++) if (a[g]) { if (mn < 0) mn = g; mx = g; }
      so += I.w[0] * (mx - mn);
    }
  }
  inline ll nCost(int n, int s) const { int ov = nLoad[n][s] - I.nmax[n][s]; return ov > 0 ? I.w[3] * ov : 0; }

  void init() {
    adm.assign(I.PT, -1); room.assign(I.PT, -1); ot.assign(I.PT, -1);
    otLoad.assign(I.T, vector<int>(I.D, 0)); otCnt = otLoad;
    sLoad.assign(I.U, vector<int>(I.D, 0)); sDistinct = sLoad;
    sOtCnt.assign(I.U, vector<vector<int>>(I.D, vector<int>(I.T, 0)));
    rCnt.assign(I.R, vector<int>(I.D, 0)); rA = rCnt; rB = rCnt;
    rAge.assign(I.R, vector<array<int,4>>(I.D, array<int,4>{0,0,0,0}));
    rPat.assign(I.R, vector<vector<int>>(I.D));
    rn.assign(I.R, vector<int>(I.S, -1));
    nLoad.assign(I.N, vector<int>(I.S, 0));
    pcnt.assign(I.PT, vector<int>(I.N, 0)); pdist.assign(I.PT, 0);
    soft = 0; hard = 0;
    for (int p = 0; p < I.P; p++) if (!I.mand[p]) soft += I.w[7]; else hard += 1; // unscheduled mandatory count as hard
  }
  // nurse cover initially: assign random working nurse to each room-shift
  void initNurses(mt19937& rng) {
    for (int r = 0; r < I.R; r++) for (int s = 0; s < I.S; s++) {
      auto& v = I.shiftNurses[s];
      rn[r][s] = v.empty() ? -1 : v[rng() % v.size()];
    }
  }
  // insert patient p (or occupant) at day d room r ot t
  void insert(int p, int d, int r, int t) {
    adm[p] = d; room[p] = r; ot[p] = t;
    ll so = 0, ha = 0;
    if (p < I.P) {
      if (I.mand[p]) hard -= 1; else soft -= I.w[7];
      soft += I.w[6] * (d - I.rel[p]);
      int u = I.surg[p];
      otCost(t, d, so, ha); sCost(u, d, so, ha); soft -= so; hard -= ha; so = ha = 0;
      otLoad[t][d] += I.dur[p]; otCnt[t][d]++;
      sLoad[u][d] += I.dur[p]; if (sOtCnt[u][d][t]++ == 0) sDistinct[u][d]++;
      otCost(t, d, so, ha); sCost(u, d, so, ha); soft += so; hard += ha; so = ha = 0;
    }
    int e = min(I.D, d + I.los[p]);
    for (int dd = d; dd < e; dd++) {
      rCost(r, dd, so, ha); soft -= so; hard -= ha; so = ha = 0;
      rCnt[r][dd]++; (I.gender[p] ? rB : rA)[r][dd]++; rAge[r][dd][I.age[p]]++; rPat[r][dd].push_back(p);
      rCost(r, dd, so, ha); soft += so; hard += ha; so = ha = 0;
      for (int s = dd * I.SPD; s < (dd + 1) * I.SPD; s++) {
        int n = rn[r][s]; int rs = s - d * I.SPD;
        if (n < 0) { hard += 1; continue; }
        soft -= nCost(n, s); nLoad[n][s] += I.wl[p][rs]; soft += nCost(n, s);
        int k = I.sk[p][rs] - I.nskill[n]; if (k > 0) soft += I.w[1] * k;
        if (pcnt[p][n]++ == 0) { pdist[p]++; soft += I.w[2]; }
      }
    }
  }
  void remove(int p) {
    int d = adm[p], r = room[p], t = ot[p];
    ll so = 0, ha = 0;
    if (p < I.P) {
      if (I.mand[p]) hard += 1; else soft += I.w[7];
      soft -= I.w[6] * (d - I.rel[p]);
      int u = I.surg[p];
      otCost(t, d, so, ha); sCost(u, d, so, ha); soft -= so; hard -= ha; so = ha = 0;
      otLoad[t][d] -= I.dur[p]; otCnt[t][d]--;
      sLoad[u][d] -= I.dur[p]; if (--sOtCnt[u][d][t] == 0) sDistinct[u][d]--;
      otCost(t, d, so, ha); sCost(u, d, so, ha); soft += so; hard += ha; so = ha = 0;
    }
    int e = min(I.D, d + I.los[p]);
    for (int dd = d; dd < e; dd++) {
      rCost(r, dd, so, ha); soft -= so; hard -= ha; so = ha = 0;
      rCnt[r][dd]--; (I.gender[p] ? rB : rA)[r][dd]--; rAge[r][dd][I.age[p]]--;
      auto& v = rPat[r][dd]; for (size_t i = 0; i < v.size(); i++) if (v[i] == p) { v[i] = v.back(); v.pop_back(); break; }
      rCost(r, dd, so, ha); soft += so; hard += ha; so = ha = 0;
      for (int s = dd * I.SPD; s < (dd + 1) * I.SPD; s++) {
        int n = rn[r][s]; int rs = s - d * I.SPD;
        if (n < 0) { hard -= 1; continue; }
        soft -= nCost(n, s); nLoad[n][s] -= I.wl[p][rs]; soft += nCost(n, s);
        int k = I.sk[p][rs] - I.nskill[n]; if (k > 0) soft -= I.w[1] * k;
        if (--pcnt[p][n] == 0) { pdist[p]--; soft -= I.w[2]; }
      }
    }
    adm[p] = -1; room[p] = -1; ot[p] = -1;
  }
  // change nurse of room r shift s to n2
  void setNurse(int r, int s, int n2) {
    int n1 = rn[r][s]; if (n1 == n2) return;
    int d = s / I.SPD;
    auto& v = rPat[r][d];
    int load = 0;
    for (int p : v) {
      int rs = s - adm[p] * I.SPD; load += I.wl[p][rs];
      if (n1 >= 0) {
        int k = I.sk[p][rs] - I.nskill[n1]; if (k > 0) soft -= I.w[1] * k;
        if (--pcnt[p][n1] == 0) { pdist[p]--; soft -= I.w[2]; }
      } else hard -= 1;
      int k = I.sk[p][rs] - I.nskill[n2]; if (k > 0) soft += I.w[1] * k;
      if (pcnt[p][n2]++ == 0) { pdist[p]++; soft += I.w[2]; }
    }
    if (load) {
      if (n1 >= 0) { soft -= nCost(n1, s); nLoad[n1][s] -= load; soft += nCost(n1, s); }
      soft -= nCost(n2, s); nLoad[n2][s] += load; soft += nCost(n2, s);
    }
    rn[r][s] = n2;
  }
  ll cost() const { return soft + H * hard; }
};

// ---------------- Output ----------------
void writeSol(const State& st, const string& fn) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json x; x["id"] = I.pid[p];
    if (st.adm[p] < 0) x["admission_day"] = "none";
    else { x["admission_day"] = st.adm[p]; x["room"] = I.rid[st.room[p]]; x["operating_theater"] = I.tid[st.ot[p]]; }
    j["patients"].push_back(x);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json x; x["id"] = I.nid[n]; x["assignments"] = json::array();
    for (int s = 0; s < I.S; s++) if (I.nmax[n][s] >= 0) {
      json a; a["day"] = s / I.SPD; a["shift"] = I.shiftNames[s % I.SPD]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (st.rn[r][s] == n) a["rooms"].push_back(I.rid[r]);
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  string tmp = fn + ".tmp";
  { ofstream os(tmp); os << j.dump(1); }
  rename(tmp.c_str(), fn.c_str());
}

// ---------------- Search ----------------
using Clock = chrono::steady_clock;
Clock::time_point T0; double TL;
double elapsed() { return chrono::duration<double>(Clock::now() - T0).count(); }

mutex mtx; ll globalBest = LLONG_MAX; State globalBestState; bool haveFallback = false; State fallbackState; string outFile;

int SYNC = 3;
int PM[4] = {30, 40, 70, 82};
void runSA(int seed, int tid) {
  mt19937 rng(seed * 7919 + tid * 104729 + 1);
  auto rnd = [&](int n) { return (int)(rng() % (unsigned)n); };
  uniform_real_distribution<double> U01(0, 1);
  State st; st.H = 1000; st.init(); st.initNurses(rng);
  for (int o = I.P; o < I.PT; o++) st.insert(o, 0, I.fixedRoom[o], -1);
  // greedy construction: mandatory first, by due day; best insertion
  vector<int> order(I.P); iota(order.begin(), order.end(), 0);
  shuffle(order.begin(), order.end(), rng);
  stable_sort(order.begin(), order.end(), [&](int a, int b) { if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b]; return I.last[a] < I.last[b]; });
  for (int p : order) {
    ll best = st.cost(); int bd = -1, br = -1, bt = -1;
    for (int d = I.rel[p]; d <= I.last[p]; d++) for (int r : I.compatRooms[p]) {
      int t = rnd(I.T);
      // choose ot with existing surgeon there or best
      ll bc = LLONG_MAX; int btt = -1;
      for (int tt = 0; tt < I.T; tt++) { st.insert(p, d, r, tt); ll c = st.cost(); st.remove(p); if (c < bc) { bc = c; btt = tt; } }
      t = btt;
      if (bc < best || (I.mand[p] && bd < 0)) { best = bc; bd = d; br = r; bt = t; }
    }
    if (bd >= 0) st.insert(p, bd, br, bt);
  }
  // SA
  ll curBest = LLONG_MAX; State best = st;
  double Tstart = getenv("TS")?atof(getenv("TS")):30, Tend = getenv("TE")?atof(getenv("TE")):0.5;
  double tStart = elapsed(), tEnd = TL;
  double temp = Tstart;
  ll it = 0; int syncIdx = 0;
  vector<int> optList;
  auto pickOT = [&](int p, int d) {
    int u = I.surg[p];
    if (rnd(5)) {
      if (st.sDistinct[u][d] > 0) { for (int tt = 0; tt < I.T; tt++) if (st.sOtCnt[u][d][tt] > 0 && (st.ot[p] != tt || st.adm[p] != d || st.sOtCnt[u][d][tt] > 1)) return tt; }
      int c = 0, pick = -1;
      for (int tt = 0; tt < I.T; tt++) if (st.otCnt[tt][d] > 0 && st.otLoad[tt][d] + I.dur[p] <= I.otAvail[tt][d]) { if (rnd(++c) == 0) pick = tt; }
      if (pick >= 0) return pick;
    }
    return rnd(I.T);
  };
  auto acceptDelta = [&](ll delta) { return delta <= 0 || U01(rng) < exp(-delta / temp); };
  while (true) {
    if ((it & 255) == 0) {
      double el = elapsed(); if (el >= tEnd) break;
      double frac = (el - tStart) / (tEnd - tStart);
      temp = Tstart * pow(Tend / Tstart, frac);
      if (SYNC > 0 && syncIdx < SYNC && frac >= (double)(syncIdx + 1) / (SYNC + 1)) {
        syncIdx++;
        lock_guard<mutex> lk(mtx);
        if (globalBest < LLONG_MAX && globalBest < curBest) { ll h = st.H; st = globalBestState; st.H = h; best = st; curBest = globalBest; }
      }
      // adapt H
      if ((it & 65535) == 0) {
        if (st.hard > 0) st.H = min<ll>(st.H * 11 / 10, 100000); else st.H = max<ll>(st.H * 95 / 100, 400);
      }
    }
    it++;
    ll before = st.cost();
    int mv = rnd(100);
    if (mv < PM[0]) {
      // patient move
      int p = rnd(I.P);
      int od = st.adm[p], orr = st.room[p], ot = st.ot[p];
      if (od < 0) {
        int d = I.rel[p] + rnd(I.last[p] - I.rel[p] + 1);
        int r = I.compatRooms[p][rnd(I.compatRooms[p].size())];
        int t = pickOT(p, d);
        st.insert(p, d, r, t);
        if (!acceptDelta(st.cost() - before)) st.remove(p);
      } else {
        int k = rnd(10);
        if (k == 0 && !I.mand[p]) {
          st.remove(p);
          if (!acceptDelta(st.cost() - before)) st.insert(p, od, orr, ot);
        } else {
          int d = od, r = orr, t = ot;
          int kind = rnd(5);
          if (kind == 4) { kind = 0; d = od + (rnd(2) ? 1 : -1) * (1 + rnd(2)); if (d < I.rel[p] || d > I.last[p]) continue; }
          else if (kind == 0 || kind == 3) d = I.rel[p] + rnd(I.last[p] - I.rel[p] + 1);
          if (kind == 1 || kind == 3) r = I.compatRooms[p][rnd(I.compatRooms[p].size())];
          if (kind == 2 || kind == 3) t = rnd(I.T);
          if (kind == 0 || kind == 3) t = pickOT(p, d);
          if (d == od && r == orr && t == ot) continue;
          st.remove(p); st.insert(p, d, r, t);
          if (!acceptDelta(st.cost() - before)) { st.remove(p); st.insert(p, od, orr, ot); }
        }
      }
    } else if (mv < PM[1]) {
      // swap two scheduled patients' rooms or days/ots
      int p = rnd(I.P), q = rnd(I.P);
      if (p == q || st.adm[p] < 0 || st.adm[q] < 0) continue;
      int pd = st.adm[p], pr = st.room[p], pt = st.ot[p], qd = st.adm[q], qr = st.room[q], qt = st.ot[q];
      int kind = rnd(2);
      int npd = pd, npr = pr, npt = pt, nqd = qd, nqr = qr, nqt = qt;
      if (kind == 0) { npr = qr; nqr = pr; if (I.incompat[p][npr] || I.incompat[q][nqr] || pr == qr) continue; }
      else { npd = qd; nqd = pd; npt = qt; nqt = pt; if (npd < I.rel[p] || npd > I.last[p] || nqd < I.rel[q] || nqd > I.last[q]) continue; }
      st.remove(p); st.remove(q); st.insert(p, npd, npr, npt); st.insert(q, nqd, nqr, nqt);
      if (!acceptDelta(st.cost() - before)) { st.remove(p); st.remove(q); st.insert(p, pd, pr, pt); st.insert(q, qd, qr, qt); }
    } else if (mv < PM[2]) {
      // nurse change
      int r = rnd(I.R), s = rnd(I.S);
      if (st.rPat[r][s / I.SPD].empty()) continue;
      auto& v = I.shiftNurses[s]; if (v.size() < 2) continue;
      int n1 = st.rn[r][s], n2 = v[rnd(v.size())]; if (n1 == n2) continue;
      st.setNurse(r, s, n2);
      if (!acceptDelta(st.cost() - before)) st.setNurse(r, s, n1);
    } else if (mv < PM[3]) {
      // nurse swap between rooms in same shift
      int s = rnd(I.S), r1 = rnd(I.R), r2 = rnd(I.R);
      int d = s / I.SPD;
      if (r1 == r2 || (st.rPat[r1][d].empty() && st.rPat[r2][d].empty())) continue;
      int len = rnd(2) ? 1 : 2 + rnd(6);
      vector<int> ss;
      for (int k = 0, x = s; k < len && x < I.S; k++, x += I.SPD) if (st.rn[r1][x] != st.rn[r2][x]) ss.push_back(x);
      if (ss.empty()) continue;
      for (int x : ss) { int a = st.rn[r1][x], b = st.rn[r2][x]; st.setNurse(r1, x, b); st.setNurse(r2, x, a); }
      if (!acceptDelta(st.cost() - before)) for (int x : ss) { int a = st.rn[r1][x], b = st.rn[r2][x]; st.setNurse(r1, x, b); st.setNurse(r2, x, a); }
    } else {
      // nurse chain: assign nurse n to room r over a block of consecutive shifts (continuity)
      int r = rnd(I.R), s = rnd(I.S);
      if (st.rPat[r][s / I.SPD].empty()) continue;
      auto& v = I.shiftNurses[s]; int n = v[rnd(v.size())];
      int len = 2 + rnd(7);
      vector<pair<int,int>> old;
      int dir = rnd(2) ? I.SPD : -I.SPD;
      if (rnd(3) == 0) dir = rnd(2) ? 1 : -1;
      for (int k = 0, ss = s; k < len && ss >= 0 && ss < I.S; k++, ss += dir) {
        if (I.nmax[n][ss] < 0) break;
        if (st.rn[r][ss] == n) continue;
        old.push_back({ss, st.rn[r][ss]}); st.setNurse(r, ss, n);
      }
      if (old.empty()) continue;
      if (!acceptDelta(st.cost() - before)) for (int k = (int)old.size() - 1; k >= 0; k--) st.setNurse(r, old[k].first, old[k].second);
    }
    if (st.hard == 0 && st.soft < curBest) {
      curBest = st.soft; best = st;
      lock_guard<mutex> lk(mtx);
      if (curBest < globalBest) { globalBest = curBest; globalBestState = best; }
    }
  }
  lock_guard<mutex> lk(mtx);
  if (globalBest == LLONG_MAX && !haveFallback) { haveFallback = true; fallbackState = st; }
  fprintf(stderr, "thread %d: iters %lld best %lld cur soft %lld hard %lld\n", tid, it, curBest, st.soft, st.hard);
}

int main(int argc, char** argv) {
  T0 = Clock::now();
  if (argc < 5) { fprintf(stderr, "usage: ihtp inst sol time seed\n"); return 1; }
  if (getenv("PM")) sscanf(getenv("PM"), "%d,%d,%d,%d", &PM[0], &PM[1], &PM[2], &PM[3]);
  if (getenv("SYNC")) SYNC = atoi(getenv("SYNC"));
  readInst(argv[1]); outFile = argv[2]; double lim = atof(argv[3]); int seed = atoi(argv[4]);
  TL = max(1.0, lim * 0.97 - 1.0);
  int NT = getenv("NT")?atoi(getenv("NT")):4;
  vector<thread> th;
  for (int i = 0; i < NT; i++) th.emplace_back(runSA, seed, i);
  // periodic writer
  ll written = LLONG_MAX;
  while (elapsed() < TL) {
    this_thread::sleep_for(chrono::milliseconds(500));
    lock_guard<mutex> lk(mtx);
    if (globalBest < written) { writeSol(globalBestState, outFile); written = globalBest; }
  }
  for (auto& t : th) t.join();
  if (globalBest < LLONG_MAX) { if (globalBest < written) writeSol(globalBestState, outFile); fprintf(stderr, "best %lld\n", globalBest); }
  else { fprintf(stderr, "no feasible solution found\n"); if (haveFallback) writeSol(fallbackState, outFile); }
  return 0;
}
