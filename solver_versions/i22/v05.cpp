// IHTP solver: simulated annealing with incremental evaluation, 4 threads
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

struct Inst {
  int D, S, R, T, U, N, P, O, PP, A;
  vector<string> shiftNames, roomId, otId, nurseId, pid;
  long long wAge, wSkill, wCont, wExc, wOpen, wTr, wDelay, wUns;
  vector<int> cap;
  vector<char> mand, isOcc;
  vector<int> gender, age, los, rel, last, dur, surg, fixRoom;
  vector<vector<char>> incompat;
  vector<vector<int>> wl, sk;
  vector<int> nskill;
  vector<int> maxload;  // N*S, -1 not working
  vector<vector<int>> working; // per shift
  vector<int> surMax, otAvail; // U*D, T*D
};
Inst I;

static const long long HW = 1000;      // per hard unit
static const long long HMAND = 20000;  // per unscheduled mandatory

void readInst(const string& fn) {
  ifstream is(fn); json j; is >> j;
  I.D = j["days"]; I.S = I.D * (int)j["shift_types"].size();
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  map<string,int> ageMap; int ai = 0;
  for (auto& a : j["age_groups"]) ageMap[a] = ai++;
  I.A = ai;
  auto& w = j["weights"];
  I.wAge = w["room_mixed_age"]; I.wSkill = w["room_nurse_skill"]; I.wCont = w["continuity_of_care"];
  I.wExc = w["nurse_eccessive_workload"]; I.wOpen = w["open_operating_theater"]; I.wTr = w["surgeon_transfer"];
  I.wDelay = w["patient_delay"]; I.wUns = w["unscheduled_optional"];
  map<string,int> roomMap, otMap, surMap;
  for (auto& r : j["rooms"]) { roomMap[r["id"]] = I.roomId.size(); I.roomId.push_back(r["id"]); I.cap.push_back(r["capacity"]); }
  I.R = I.roomId.size();
  for (auto& t : j["operating_theaters"]) { otMap[t["id"]] = I.otId.size(); I.otId.push_back(t["id"]); for (auto& x : t["availability"]) I.otAvail.push_back(x); }
  I.T = I.otId.size();
  int u = 0;
  for (auto& s : j["surgeons"]) { surMap[s["id"]] = u++; for (auto& x : s["max_surgery_time"]) I.surMax.push_back(x); }
  I.U = u;
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.PP = I.P + I.O;
  auto addCommon = [&](json& p) {
    I.pid.push_back(p["id"]);
    I.gender.push_back(p["gender"] == "A" ? 0 : 1);
    I.age.push_back(ageMap[p["age_group"]]);
    I.los.push_back(p["length_of_stay"]);
    vector<int> a, b;
    for (auto& x : p["workload_produced"]) a.push_back(x);
    for (auto& x : p["skill_level_required"]) b.push_back(x);
    I.wl.push_back(a); I.sk.push_back(b);
  };
  for (auto& p : j["patients"]) {
    addCommon(p);
    I.mand.push_back(p["mandatory"] ? 1 : 0); I.isOcc.push_back(0);
    I.rel.push_back(p["surgery_release_day"]);
    I.last.push_back(p["mandatory"] ? (int)p["surgery_due_day"] : I.D - 1);
    I.dur.push_back(p["surgery_duration"]); I.surg.push_back(surMap[p["surgeon_id"]]);
    vector<char> inc(I.R, 0);
    for (auto& x : p["incompatible_room_ids"]) inc[roomMap[x]] = 1;
    I.incompat.push_back(inc); I.fixRoom.push_back(-1);
  }
  for (auto& p : j["occupants"]) {
    addCommon(p);
    I.mand.push_back(1); I.isOcc.push_back(1); I.rel.push_back(0); I.last.push_back(0);
    I.dur.push_back(0); I.surg.push_back(-1); I.incompat.push_back(vector<char>(I.R, 0));
    I.fixRoom.push_back(roomMap[p["room_id"]]);
  }
  I.N = j["nurses"].size();
  I.maxload.assign(I.N * I.S, -1); I.working.assign(I.S, {});
  map<string,int> shMap; for (int k = 0; k < (int)I.shiftNames.size(); k++) shMap[I.shiftNames[k]] = k;
  int n = 0;
  for (auto& nu : j["nurses"]) {
    I.nurseId.push_back(nu["id"]); I.nskill.push_back(nu["skill_level"]);
    for (auto& ws : nu["working_shifts"]) {
      int s = (int)ws["day"] * 3 + shMap[ws["shift"]];
      I.maxload[n * I.S + s] = ws["max_load"]; I.working[s].push_back(n);
    }
    n++;
  }
}

struct State {
  int D, S, R, T, N;
  vector<int> adm, room, ot;
  vector<vector<int>> rd; // room-day lists
  vector<int> rdCnt, rdG; // rdG: 2 per key
  vector<int> rdAge;      // A per key
  vector<int> nurse;      // R*S
  vector<int> load;       // N*S
  vector<int> pcnt;       // PP*N
  vector<int> pdist;
  vector<int> otLoad, otCnt, surLoad, surOt, surDist;
  long long soft = 0, hard = 0;
  mt19937_64 rng;

  void init(uint64_t seed) {
    D = I.D; S = I.S; R = I.R; T = I.T; N = I.N;
    rng.seed(seed);
    adm.assign(I.PP, -1); room.assign(I.PP, -1); ot.assign(I.PP, -1);
    rd.assign(R * D, {}); rdCnt.assign(R * D, 0); rdG.assign(R * D * 2, 0); rdAge.assign(R * D * I.A, 0);
    nurse.assign(R * S, -1); load.assign(N * S, 0);
    pcnt.assign(I.PP * N, 0); pdist.assign(I.PP, 0);
    otLoad.assign(T * D, 0); otCnt.assign(T * D, 0); surLoad.assign(I.U * D, 0); surOt.assign(I.U * D * T, 0); surDist.assign(I.U * D, 0);
    soft = 0; hard = 0;
    for (int p = 0; p < I.P; p++) { if (I.mand[p]) hard += HMAND; else soft += I.wUns; }
    for (int r = 0; r < R; r++) for (int s = 0; s < S; s++) {
      auto& w = I.working[s];
      nurse[r * S + s] = w.empty() ? -1 : w[rng() % w.size()];
    }
    for (int p = I.P; p < I.PP; p++) insert(p, 0, I.fixRoom[p], -1);
  }
  inline long long rdSoft(int key) {
    const int* a = &rdAge[key * I.A]; int mn = -1, mx = -1;
    for (int g = 0; g < I.A; g++) if (a[g]) { if (mn < 0) mn = g; mx = g; }
    return mn < 0 ? 0 : (mx - mn) * I.wAge;
  }
  inline long long rdHard(int key, int r) {
    long long h = 0;
    if (rdCnt[key] > I.cap[r]) h += (rdCnt[key] - I.cap[r]) * HW;
    if (rdG[2 * key] > 0 && rdG[2 * key + 1] > 0) h += HW;
    return h;
  }
  inline long long excess(int n, int s) {
    int e = load[n * S + s] - I.maxload[n * S + s];
    return e > 0 ? e * I.wExc : 0;
  }
  inline long long otCost(int key, int t, int d) {
    long long c = otCnt[key] > 0 ? I.wOpen : 0;
    // hard
    return c;
  }
  void addNurseLoad(int n, int s, int w) {
    soft -= excess(n, s); load[n * S + s] += w; soft += excess(n, s);
  }
  void insert(int p, int d, int r, int t) {
    adm[p] = d; room[p] = r; ot[p] = t;
    int los = I.los[p], e = min(D, d + los);
    const auto& wl = I.wl[p]; const auto& sk = I.sk[p];
    int* pc = &pcnt[p * N];
    for (int dd = d; dd < e; dd++) {
      int key = r * D + dd;
      soft -= rdSoft(key); hard -= rdHard(key, r);
      rd[key].push_back(p); rdCnt[key]++; rdG[2 * key + I.gender[p]]++; rdAge[key * I.A + I.age[p]]++;
      soft += rdSoft(key); hard += rdHard(key, r);
      for (int k = 0; k < 3; k++) {
        int s = dd * 3 + k, n = nurse[r * S + s], i = (dd - d) * 3 + k;
        if (n < 0) { hard += HW; continue; }
        addNurseLoad(n, s, wl[i]);
        int dif = sk[i] - I.nskill[n]; if (dif > 0) soft += dif * I.wSkill;
        if (pc[n]++ == 0) pdist[p]++;
      }
    }
    soft += pdist[p] * I.wCont;
    if (I.isOcc[p]) return;
    int key = t * D + d, du = I.dur[p];
    if (otCnt[key]++ == 0) soft += I.wOpen;
    { int a = I.otAvail[key]; long long b = max(0, otLoad[key] - a); otLoad[key] += du; hard += (max(0, otLoad[key] - a) - b) * HW; }
    int u = I.surg[p], sk2 = u * D + d;
    { int a = I.surMax[sk2]; long long b = max(0, surLoad[sk2] - a); surLoad[sk2] += du; hard += (max(0, surLoad[sk2] - a) - b) * HW; }
    if (surOt[sk2 * T + t]++ == 0) { if (surDist[sk2] >= 1) soft += I.wTr; surDist[sk2]++; }
    soft += (d - I.rel[p]) * I.wDelay;
    if (I.mand[p]) hard -= HMAND; else soft -= I.wUns;
  }
  void remove(int p) {
    int d = adm[p], r = room[p], t = ot[p];
    int los = I.los[p], e = min(D, d + los);
    const auto& wl = I.wl[p]; const auto& sk = I.sk[p];
    int* pc = &pcnt[p * N];
    soft -= pdist[p] * I.wCont;
    for (int dd = d; dd < e; dd++) {
      int key = r * D + dd;
      soft -= rdSoft(key); hard -= rdHard(key, r);
      auto& v = rd[key];
      for (size_t i = 0; i < v.size(); i++) if (v[i] == p) { v[i] = v.back(); v.pop_back(); break; }
      rdCnt[key]--; rdG[2 * key + I.gender[p]]--; rdAge[key * I.A + I.age[p]]--;
      soft += rdSoft(key); hard += rdHard(key, r);
      for (int k = 0; k < 3; k++) {
        int s = dd * 3 + k, n = nurse[r * S + s], i = (dd - d) * 3 + k;
        if (n < 0) { hard -= HW; continue; }
        addNurseLoad(n, s, -wl[i]);
        int dif = sk[i] - I.nskill[n]; if (dif > 0) soft -= dif * I.wSkill;
        if (--pc[n] == 0) pdist[p]--;
      }
    }
    adm[p] = -1; room[p] = -1; ot[p] = -1;
    if (I.isOcc[p]) return;
    int key = t * D + d, du = I.dur[p];
    if (--otCnt[key] == 0) soft -= I.wOpen;
    { int a = I.otAvail[key]; long long b = max(0, otLoad[key] - a); otLoad[key] -= du; hard += (max(0, otLoad[key] - a) - b) * HW; }
    int u = I.surg[p], sk2 = u * D + d;
    { int a = I.surMax[sk2]; long long b = max(0, surLoad[sk2] - a); surLoad[sk2] -= du; hard += (max(0, surLoad[sk2] - a) - b) * HW; }
    if (--surOt[sk2 * T + t] == 0) { surDist[sk2]--; if (surDist[sk2] >= 1) soft -= I.wTr; }
    soft -= (d - I.rel[p]) * I.wDelay;
    if (I.mand[p]) hard += HMAND; else soft += I.wUns;
  }
  void setNurse(int r, int s, int n2) {
    int key = r * S + s, n1 = nurse[key];
    if (n1 == n2) return;
    int d = s / 3, sum = 0;
    for (int q : rd[r * D + d]) {
      int i = s - adm[q] * 3, w = I.wl[q][i], rq = I.sk[q][i];
      sum += w;
      int* pc = &pcnt[q * N];
      if (n1 >= 0) {
        int dif = rq - I.nskill[n1]; if (dif > 0) soft -= dif * I.wSkill;
        if (--pc[n1] == 0) { pdist[q]--; soft -= I.wCont; }
      } else hard -= HW;
      int dif = rq - I.nskill[n2]; if (dif > 0) soft += dif * I.wSkill;
      if (pc[n2]++ == 0) { pdist[q]++; soft += I.wCont; }
    }
    if (n1 >= 0) addNurseLoad(n1, s, -sum);
    addNurseLoad(n2, s, sum);
    nurse[key] = n2;
  }
  long long obj() const { return soft + hard; }
  void loadFrom(const vector<int>& a, const vector<int>& rm, const vector<int>& o, const vector<int>& nu) {
    for (int p = 0; p < I.P; p++) if (adm[p] >= 0) remove(p);
    for (int r = 0; r < R; r++) for (int s = 0; s < S; s++) if (nu[r * S + s] >= 0) setNurse(r, s, nu[r * S + s]);
    for (int p = 0; p < I.P; p++) if (a[p] >= 0) insert(p, a[p], rm[p], o[p]);
  }
};

struct Best {
  mutex m; long long cost = LLONG_MAX; vector<int> adm, room, ot, nurse;
};
Best gbest;
chrono::steady_clock::time_point T0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

void writeSol(const string& fn) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json o; o["id"] = I.pid[p];
    if (gbest.adm.empty() || gbest.adm[p] < 0) o["admission_day"] = "none";
    else { o["admission_day"] = gbest.adm[p]; o["room"] = I.roomId[gbest.room[p]]; o["operating_theater"] = I.otId[gbest.ot[p]]; }
    j["patients"].push_back(o);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json o; o["id"] = I.nurseId[n]; o["assignments"] = json::array();
    for (int s = 0; s < I.S; s++) if (I.maxload[n * I.S + s] >= 0) {
      json a; a["day"] = s / 3; a["shift"] = I.shiftNames[s % 3]; a["rooms"] = json::array();
      if (!gbest.nurse.empty()) for (int r = 0; r < I.R; r++) if (gbest.nurse[r * I.S + s] == n) a["rooms"].push_back(I.roomId[r]);
      o["assignments"].push_back(a);
    }
    j["nurses"].push_back(o);
  }
  ofstream os(fn); os << j.dump(1) << endl;
}

void worker(int tid, uint64_t seed, double tlim) {
  State st; st.init(seed * 7919 + tid * 104729 + 1);
  auto& rng = st.rng;
  auto rnd = [&](int n) { return (int)(rng() % (uint64_t)n); };
  auto rf = [&]() { return (rng() >> 11) * (1.0 / 9007199254740992.0); };
  int P = I.P, D = I.D, R = I.R, T = I.T, S = I.S;
  vector<vector<int>> compRooms(P), bySurg(I.U);
  for (int p = 0; p < P; p++) bySurg[I.surg[p]].push_back(p);
  for (int p = 0; p < P; p++) for (int r = 0; r < R; r++) if (!I.incompat[p][r]) compRooms[p].push_back(r);
  double Tstart = getenv("TS")?atof(getenv("TS")):200, Tend = getenv("TE")?atof(getenv("TE")):0.5;
  double start = elapsed(), dur = tlim - start;
  long long localBest = LLONG_MAX;
  vector<pair<int,int>> undoN; // (key, old nurse)
  long long it = 0; double temp = Tstart;
  int MVR = getenv("MVR") ? atoi(getenv("MVR")) : 100;
  double syncPts[4] = {0.4, 0.6, 0.8, 0.9}; int syncIdx = 0;
  auto saveBest = [&]() {
    long long c = st.soft;
    if (st.hard == 0 && c < localBest) {
      localBest = c;
      lock_guard<mutex> lk(gbest.m);
      if (c < gbest.cost) { gbest.cost = c; gbest.adm = st.adm; gbest.room = st.room; gbest.ot = st.ot; gbest.nurse = st.nurse; }
    }
  };
  struct PS { int p, d, r, t; };
  vector<PS> undoP;
    auto movePat = [&](int p, int d, int r, int t) {
      undoP.push_back({p, st.adm[p], st.room[p], st.ot[p]});
      if (st.adm[p] >= 0) st.remove(p);
      if (d >= 0) st.insert(p, d, r, t);
    };
  auto roomFits = [&](int p, int d, int r) {
    if (I.incompat[p][r]) return false;
    int e = min(D, d + I.los[p]), og = 1 - I.gender[p];
    for (int dd = d; dd < e; dd++) { int key = r * D + dd; if (st.rdCnt[key] >= I.cap[r] || st.rdG[2 * key + og] > 0) return false; }
    return true;
  };
  vector<int> cand; cand.reserve(64);
  auto pickOT = [&](int p, int d) {
    int du = I.dur[p], u = I.surg[p];
    int best = -1, bs = -1;
    for (int t = 0; t < T; t++) {
      int key = t * D + d;
      if (st.otLoad[key] + du > I.otAvail[key]) continue;
      int sc = (st.surOt[(u * D + d) * T + t] > 0 ? 4 : 0) + (st.otCnt[key] > 0 ? 2 : 0) + rnd(2);
      if (sc > bs) { bs = sc; best = t; }
    }
    return best;
  };
  auto pickDay = [&](int p) {
    int w = I.last[p] - I.rel[p] + 1;
    int x = rnd(3);
    if (x == 0) return I.rel[p] + rnd(w);
    if (x == 1 && st.adm[p] >= 0) { int d = st.adm[p] + rnd(7) - 3; return max(I.rel[p], min(I.last[p], d)); }
    return I.rel[p] + rnd(min(w, 1 + rnd(7)));
  };
  // smart relocate: p currently anywhere; tries feasible placement; returns success
  auto smartPlace = [&](int p, int tries) {
    int u = I.surg[p], du = I.dur[p];
    int a0 = st.adm[p], r0 = st.room[p], t0 = st.ot[p];
    if (a0 >= 0) st.remove(p);
    for (int k = 0; k < tries; k++) {
      int d = pickDay(p);
      if (st.surLoad[u * D + d] + du > I.surMax[u * D + d]) continue;
      int t = pickOT(p, d); if (t < 0) continue;
      cand.clear();
      for (int r = 0; r < R; r++) if (roomFits(p, d, r)) cand.push_back(r);
      if (cand.empty()) continue;
      int r = cand[rnd(cand.size())];
      undoP.push_back({p, a0, r0, t0});
      st.insert(p, d, r, t);
      return true;
    }
    if (a0 >= 0) st.insert(p, a0, r0, t0);
    return false;
  };
  auto ejectInsert = [&](int p) {
    int u = I.surg[p], du = I.dur[p];
    int d = pickDay(p);
    int a0 = st.adm[p];
    if (a0 >= 0) movePat(p, -1, 0, 0);
    vector<int> ej;
    if (st.surLoad[u * D + d] + du > I.surMax[u * D + d] || rf() < 0.1) {
      if (du > I.surMax[u * D + d]) return false;
      cand.clear();
      for (int q = 0; q < P; q++) if (st.adm[q] == d && I.surg[q] == u) cand.push_back(q);
      shuffle(cand.begin(), cand.end(), rng);
      vector<int> c2 = cand;
      for (int q : c2) { if (st.surLoad[u * D + d] + du <= I.surMax[u * D + d]) break; movePat(q, -1, 0, 0); ej.push_back(q); }
    }
    int t = pickOT(p, d);
    if (t < 0) {
      t = rnd(T);
      if (du > I.otAvail[t * D + d]) return false;
      cand.clear();
      for (int q = 0; q < P; q++) if (st.adm[q] == d && st.ot[q] == t) cand.push_back(q);
      shuffle(cand.begin(), cand.end(), rng);
      vector<int> c2 = cand;
      for (int q : c2) { if (st.otLoad[t * D + d] + du <= I.otAvail[t * D + d]) break; movePat(q, -1, 0, 0); ej.push_back(q); }
    }
    int r = compRooms[p][rnd(compRooms[p].size())];
    movePat(p, d, r, t);
    int e = min(D, d + I.los[p]), og = 1 - I.gender[p];
    for (int dd = d; dd < e; dd++) {
      int key = r * D + dd;
      while (st.rdCnt[key] > I.cap[r] || st.rdG[2 * key + og] > 0) {
        auto& v = st.rd[key];
        cand.clear();
        bool gmix = st.rdG[2 * key + og] > 0;
        for (int q : v) if (q != p && (!gmix || I.gender[q] == og)) cand.push_back(q);
        if (cand.empty()) return false;
        int q = cand[rnd(cand.size())];
        if (I.isOcc[q]) return false;
        movePat(q, -1, 0, 0);
        ej.push_back(q);
      }
    }
    for (int q : ej) { if (!smartPlace(q, 3) && I.mand[q]) return false; }
    return true;
  };
  while (true) {
    if ((it & 255) == 0) {
      double el = elapsed(); if (el >= tlim) break;
      double frac = (el - start) / dur;
      if (syncIdx < 4 && frac >= syncPts[syncIdx]) {
        syncIdx++;
        lock_guard<mutex> lk(gbest.m);
        if (gbest.cost < LLONG_MAX && st.obj() > gbest.cost) { st.loadFrom(gbest.adm, gbest.room, gbest.ot, gbest.nurse); localBest = st.soft; }
      }
      temp = Tstart * pow(Tend / Tstart, frac);
    }
    it++;
    long long before = st.obj();
    undoP.clear(); undoN.clear();
    int mv = rnd(MVR);
    auto chNurse = [&](int r, int s, int n) {
      int key = r * S + s; undoN.push_back({key, st.nurse[key]}); st.setNurse(r, s, n);
    };
    if (mv < 15) {
      int p = rnd(P);
      if (!smartPlace(p, 5)) continue;
    } else if (mv < 17) {
      // close an OT-day: move its patients to other open OTs on same day
      int p = rnd(P); if (st.adm[p] < 0) continue;
      int d = st.adm[p], t = st.ot[p];
      cand.clear();
      for (int q = 0; q < P; q++) if (st.adm[q] == d && st.ot[q] == t) cand.push_back(q);
      vector<int> qs = cand;
      bool ok = true;
      for (int q : qs) {
        int du = I.dur[q], bt = -1, bs = -1;
        for (int t2 = 0; t2 < T; t2++) {
          if (t2 == t) continue;
          int key = t2 * D + d;
          if (st.otCnt[key] == 0 || st.otLoad[key] + du > I.otAvail[key]) continue;
          int sc = (st.surOt[(I.surg[q] * D + d) * T + t2] > 0 ? 2 : 0) + rnd(2);
          if (sc > bs) { bs = sc; bt = t2; }
        }
        if (bt < 0) { ok = false; break; }
        movePat(q, d, st.room[q], bt);
      }
      if (!ok && undoP.empty()) continue;
    } else if (mv < 22) {
      int p = rnd(P);
      if (st.hard >= HMAND && rf() < 0.5) { for (int q = 0; q < P; q++) if (I.mand[q] && st.adm[q] < 0) { p = q; break; } }
      if (st.adm[p] >= 0 && rf() < 0.5) continue;
      ejectInsert(p);
    } else if (mv < 50) {
      int p = rnd(P);
      int a = st.adm[p];
      if (a < 0) {
        int d = I.rel[p] + rnd(I.last[p] - I.rel[p] + 1);
        if (rf() < 0.5) d = I.rel[p] + rnd(min(3, I.last[p] - I.rel[p] + 1));
        movePat(p, d, compRooms[p][rnd(compRooms[p].size())], rnd(T));
      } else {
        int k = rnd(10);
        if (k == 0 && !I.mand[p]) movePat(p, -1, 0, 0);
        else if (k < 3) movePat(p, a, compRooms[p][rnd(compRooms[p].size())], st.ot[p]);
        else if (k < 5) movePat(p, a, st.room[p], rnd(T));
        else if (k < 8) {
          int d = I.rel[p] + rnd(I.last[p] - I.rel[p] + 1);
          if (rf() < 0.5) { d = a + rnd(5) - 2; d = max(I.rel[p], min(I.last[p], d)); }
          movePat(p, d, st.room[p], rf() < 0.5 ? st.ot[p] : rnd(T));
        } else {
          int d = I.rel[p] + rnd(I.last[p] - I.rel[p] + 1);
          movePat(p, d, compRooms[p][rnd(compRooms[p].size())], rnd(T));
        }
      }
    } else if (mv < 60) {
      // swap two patients' rooms or days
      int p1 = rnd(P), p2 = rnd(P);
      if (st.adm[p1] < 0) continue;
      if (rf() < 0.5) { auto& L = bySurg[I.surg[p1]]; p2 = L[rnd(L.size())]; }
      if (p1 == p2) continue;
      if (st.adm[p2] < 0) {
        // replace scheduled optional p1 by unscheduled p2
        if (I.mand[p1]) continue;
        int d1 = st.adm[p1], r1 = st.room[p1], t1 = st.ot[p1];
        if (I.incompat[p2][r1]) continue;
        movePat(p1, -1, 0, 0);
        if (d1 >= I.rel[p2] && d1 <= I.last[p2] && rf() < 0.7) movePat(p2, d1, r1, t1);
        else if (!smartPlace(p2, 5)) { int d = max(I.rel[p2], min(I.last[p2], d1)); movePat(p2, d, r1, t1); }
      } else {
        int r1 = st.room[p1], r2 = st.room[p2];
        if (rf() < 0.6) {
          if (r1 == r2 || I.incompat[p1][r2] || I.incompat[p2][r1]) continue;
          int d1 = st.adm[p1], t1 = st.ot[p1], d2 = st.adm[p2], t2 = st.ot[p2];
          movePat(p1, d1, r2, t1); movePat(p2, d2, r1, t2);
        } else {
          int d1 = st.adm[p1], t1 = st.ot[p1], d2 = st.adm[p2], t2 = st.ot[p2];
          if (d1 == d2) continue;
          if (d2 < I.rel[p1] || d2 > I.last[p1] || d1 < I.rel[p2] || d1 > I.last[p2]) continue;
          if (I.incompat[p1][r2] || I.incompat[p2][r1]) continue;
          movePat(p1, -1, 0, 0); movePat(p2, -1, 0, 0);
          movePat(p1, d2, r2, t2); movePat(p2, d1, r1, t1);
        }
      }
    } else {
      // nurse moves, focus on occupied room-shifts
      int q = rnd(I.PP);
      if (st.adm[q] < 0) continue;
      int r = st.room[q];
      int e = min(D, st.adm[q] + I.los[q]);
      int dd = st.adm[q] + rnd(e - st.adm[q]);
      int s = dd * 3 + rnd(3);
      auto& w = I.working[s]; if (w.size() < 2) continue;
      int k = rnd(15);
      if (k >= 13) {
        // swap room sets of two nurses over a block of same-type shifts
        int n1 = st.nurse[r * S + s], n2 = w[rnd(w.size())];
        if (n1 == n2 || n1 < 0) continue;
        int span = rnd(6), sh = s % 3;
        for (int x = max(0, dd - span); x <= min(D - 1, dd + span); x++) {
          int s2 = x * 3 + sh;
          if (I.maxload[n1 * S + s2] < 0 || I.maxload[n2 * S + s2] < 0) continue;
          for (int r2 = 0; r2 < R; r2++) {
            int cur = st.nurse[r2 * S + s2];
            if (cur == n1) chNurse(r2, s2, n2); else if (cur == n2) chNurse(r2, s2, n1);
          }
        }
        if (undoN.empty()) continue;
      } else if (k >= 10) {
        // patient-centric: pick nurse already serving q, assign it on shift type of s over q's stay
        cand.clear();
        for (int n = 0; n < I.N; n++) if (st.pcnt[q * I.N + n] > 0 && I.maxload[n * S + s] >= 0) cand.push_back(n);
        int n = cand.empty() ? w[rnd(w.size())] : cand[rnd(cand.size())];
        int sh = s % 3;
        for (int x = st.adm[q]; x < e; x++) { int s2 = x * 3 + sh; if (I.maxload[n * S + s2] >= 0) chNurse(r, s2, n); }
        if (undoN.empty()) continue;
      } else if (k < 4) {
        chNurse(r, s, w[rnd(w.size())]);
      } else if (k < 6) {
        int r2 = rnd(R); if (r2 == r) continue;
        int n1 = st.nurse[r * S + s], n2 = st.nurse[r2 * S + s];
        if (n1 == n2) continue;
        chNurse(r, s, n2); chNurse(r2, s, n1);
      } else {
        // block: assign nurse n to room r for consecutive shifts covering the patient's stay
        int n = (rf() < 0.5) ? st.nurse[r * S + s] : w[rnd(w.size())];
        int span = 1 + rnd(8);
        int sh = s % 3;
        bool allTypes = rf() < 0.3;
        for (int x = dd - span; x <= dd + span; x++) {
          if (x < 0 || x >= D) continue;
          for (int y = 0; y < 3; y++) {
            if (!allTypes && y != sh) continue;
            int s2 = x * 3 + y;
            if (I.maxload[n * S + s2] >= 0) chNurse(r, s2, n);
          }
        }
        if (undoN.empty()) continue;
      }
    }
    long long after = st.obj();
    long long delta = after - before;
    if (delta <= 0 || rf() < exp(-delta / temp)) {
      if (delta < 0 || st.hard == 0) saveBest();
    } else {
      for (int i = (int)undoN.size() - 1; i >= 0; i--) st.setNurse(undoN[i].first / S, undoN[i].first % S, undoN[i].second);
      for (int i = (int)undoP.size() - 1; i >= 0; i--) {
        auto& u = undoP[i];
        if (st.adm[u.p] >= 0) st.remove(u.p);
        if (u.d >= 0) st.insert(u.p, u.d, u.r, u.t);
      }
    }
  }
  if (tid == 0) fprintf(stderr, "thread %d iters %lld localBest %lld cur soft %lld hard %lld\n", tid, it, localBest, st.soft, st.hard);
}

int main(int argc, char** argv) {
  T0 = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: ihtp inst sol time seed\n"); return 1; }
  string inst = argv[1], sol = argv[2]; double tl = atof(argv[3]); uint64_t seed = atoll(argv[4]);
  readInst(inst);
  double tlim = tl - 1.0 - 0.02 * tl; if (tlim < tl * 0.5) tlim = tl * 0.5;
  int nth = getenv("NTH")?atoi(getenv("NTH")):4;
  vector<thread> th;
  for (int i = 0; i < nth; i++) th.emplace_back(worker, i, seed, tlim);
  for (auto& t : th) t.join();
  fprintf(stderr, "best %lld\n", gbest.cost);
  writeSol(sol);
  return 0;
}
