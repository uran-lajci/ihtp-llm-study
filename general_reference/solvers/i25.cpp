// IHTP solver: greedy construction + simulated annealing, multi-threaded
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

static chrono::steady_clock::time_point T_START;
static double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T_START).count(); }

struct Instance {
  int D, S, R, T, N, P, O, PO, L, A;
  int wAge, wSk, wCont, wWl, wOpen, wTr, wDel, wUns;
  vector<string> shiftNames, roomId, otId, nurseId, personId;
  vector<int> cap;
  vector<vector<int>> otAvail;   // [t][d]
  vector<vector<int>> surgMax;   // [s][d]
  vector<int> nskill;
  vector<vector<int>> nmax;      // [n][s] -1 if not working
  vector<vector<int>> working;   // [s] -> nurses
  // persons
  vector<int> gender, age, los, mand, rel, last, dur, surg, occRoom;
  vector<vector<int>> wl, sk;    // relative shift
  vector<vector<int>> compat;    // compatible rooms for patients
  vector<vector<char>> isCompat;
};

Instance I;

void readInstance(const string& fn) {
  ifstream is(fn); json j; is >> j;
  I.D = j["days"]; I.L = j["skill_levels"];
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  int SPD = I.shiftNames.size();
  if (SPD != 3) { /* generic */ }
  I.S = I.D * SPD;
  vector<string> ages; for (auto& a : j["age_groups"]) ages.push_back(a);
  I.A = ages.size();
  auto w = j["weights"];
  I.wAge = w["room_mixed_age"]; I.wSk = w["room_nurse_skill"]; I.wCont = w["continuity_of_care"];
  I.wWl = w["nurse_eccessive_workload"]; I.wOpen = w["open_operating_theater"]; I.wTr = w["surgeon_transfer"];
  I.wDel = w["patient_delay"]; I.wUns = w["unscheduled_optional"];
  map<string,int> roomIdx, surgIdx, ageIdx, shiftIdx;
  for (int i = 0; i < I.A; i++) ageIdx[ages[i]] = i;
  for (int i = 0; i < SPD; i++) shiftIdx[I.shiftNames[i]] = i;
  for (auto& r : j["rooms"]) { roomIdx[r["id"]] = I.roomId.size(); I.roomId.push_back(r["id"]); I.cap.push_back(r["capacity"]); }
  I.R = I.roomId.size();
  for (auto& s : j["surgeons"]) { surgIdx[s["id"]] = I.surgMax.size(); vector<int> v; for (auto& x : s["max_surgery_time"]) v.push_back(x); I.surgMax.push_back(v); }
  for (auto& t : j["operating_theaters"]) { I.otId.push_back(t["id"]); vector<int> v; for (auto& x : t["availability"]) v.push_back(x); I.otAvail.push_back(v); }
  I.T = I.otId.size();
  I.working.assign(I.S, {});
  for (auto& n : j["nurses"]) {
    int id = I.nurseId.size(); I.nurseId.push_back(n["id"]); I.nskill.push_back(n["skill_level"]);
    vector<int> m(I.S, -1);
    for (auto& ws : n["working_shifts"]) { int s = (int)ws["day"] * SPD + shiftIdx[ws["shift"]]; m[s] = ws["max_load"]; I.working[s].push_back(id); }
    I.nmax.push_back(m);
  }
  I.N = I.nurseId.size();
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.PO = I.P + I.O;
  auto addCommon = [&](json& p) {
    I.personId.push_back(p["id"]);
    I.gender.push_back(p["gender"] == "A" ? 0 : 1);
    I.age.push_back(ageIdx[p["age_group"]]);
    I.los.push_back(p["length_of_stay"]);
    vector<int> a, b; for (auto& x : p["workload_produced"]) a.push_back(x); for (auto& x : p["skill_level_required"]) b.push_back(x);
    I.wl.push_back(a); I.sk.push_back(b);
  };
  for (auto& p : j["patients"]) {
    addCommon(p);
    bool m = p["mandatory"]; I.mand.push_back(m);
    I.rel.push_back(p["surgery_release_day"]);
    I.last.push_back(m ? (int)p["surgery_due_day"] : I.D - 1);
    I.dur.push_back(p["surgery_duration"]);
    I.surg.push_back(surgIdx[p["surgeon_id"]]);
    I.occRoom.push_back(-1);
    vector<char> c(I.R, 1); for (auto& r : p["incompatible_room_ids"]) c[roomIdx[r]] = 0;
    vector<int> cl; for (int r = 0; r < I.R; r++) if (c[r]) cl.push_back(r);
    I.isCompat.push_back(c); I.compat.push_back(cl);
  }
  for (auto& p : j["occupants"]) {
    addCommon(p);
    I.mand.push_back(1); I.rel.push_back(0); I.last.push_back(0); I.dur.push_back(0); I.surg.push_back(-1);
    I.occRoom.push_back(roomIdx[p["room_id"]]);
    I.isCompat.push_back(vector<char>(I.R, 1)); I.compat.push_back({});
  }
}

long long HW = 200;

struct RNG {
  uint64_t s;
  RNG(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ULL + 12345) {}
  uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
  int operator()(int n) { return (int)(next() % (uint64_t)n); }
  double unif() { return (next() >> 11) * (1.0 / 9007199254740992.0); }
};

struct State {
  int D, S, R, T, N, PO, P, L, A;
  vector<int> adm, rm, ot;
  vector<int> rdCnt, rdG, rdAge;        // [r*D+d], [..*2+g], [..*A+a]
  vector<vector<int>> rdList;
  vector<int> rsSk, rsWl, nurse;        // [(r*S+s)*L+l], [r*S+s]
  vector<int> nload;                    // [n*S+s]
  vector<int> pnc, pdist;               // [i*N+n]
  vector<int> sdLoad, sdt, sdDist;      // [sg*D+d], [(sg*D+d)*T+t]
  vector<int> otLoad, otCnt;            // [t*D+d]
  long long cost = 0; long long hard = 0; long long hw = 200;
  void setHW(long long nh) { cost += (nh - hw) * hard; hw = nh; }

  void init() {
    D = I.D; S = I.S; R = I.R; T = I.T; N = I.N; PO = I.PO; P = I.P; L = I.L; A = I.A;
    adm.assign(PO, -1); rm.assign(PO, -1); ot.assign(PO, -1);
    rdCnt.assign(R * D, 0); rdG.assign(R * D * 2, 0); rdAge.assign(R * D * A, 0); rdList.assign(R * D, {});
    rsSk.assign(R * S * L, 0); rsWl.assign(R * S, 0); nurse.assign(R * S, -1);
    nload.assign(N * S, 0); pnc.assign(PO * N, 0); pdist.assign(PO, 0);
    int SG = I.surgMax.size();
    sdLoad.assign(SG * D, 0); sdt.assign(SG * D * T, 0); sdDist.assign(SG * D, 0);
    otLoad.assign(T * D, 0); otCnt.assign(T * D, 0);
    cost = 0; hard = 0;
    for (int i = 0; i < P; i++) { if (I.mand[i]) { cost += hw * 10; hard += 10; } else cost += I.wUns; }
  }
  // component costs (returns cost, adds hard into h)
  inline long long rdCost(int r, int d, long long& h) const {
    int k = r * D + d; int c = rdCnt[k];
    if (c == 0) return 0;
    long long hh = max(0, c - I.cap[r]) + min(rdG[2 * k], rdG[2 * k + 1]);
    int mn = 0, mx = A - 1;
    const int* ag = &rdAge[k * A];
    while (ag[mn] == 0) mn++;
    while (ag[mx] == 0) mx--;
    h += hh;
    return hh * hw + (long long)I.wAge * (mx - mn);
  }
  inline long long rsCost(int r, int s) const {
    int n = nurse[r * S + s]; int sk = I.nskill[n];
    const int* c = &rsSk[(r * S + s) * L];
    long long v = 0;
    for (int l = sk + 1; l < L; l++) v += (long long)c[l] * (l - sk);
    return v * I.wSk;
  }
  inline long long neCost(int n, int s) const {
    return (long long)I.wWl * max(0, nload[n * S + s] - I.nmax[n][s]);
  }
  inline long long sdCost(int sg, int d, long long& h) const {
    int k = sg * D + d;
    long long hh = max(0, sdLoad[k] - I.surgMax[sg][d]);
    h += hh;
    return hh * hw + (long long)I.wTr * max(0, sdDist[k] - 1);
  }
  inline long long otCost(int t, int d, long long& h) const {
    int k = t * D + d;
    long long hh = max(0, otLoad[k] - I.otAvail[t][d]);
    h += hh;
    return hh * hw + (long long)I.wOpen * (otCnt[k] > 0);
  }
  inline long long unschedCost(int i, long long& h) const {
    if (I.mand[i]) { h += 10; return hw * 10; }
    return I.wUns;
  }

  // add person i
  void add(int i, int d, int r, int t) {
    long long dc = 0, dh = 0;
    adm[i] = d; rm[i] = r; ot[i] = t;
    int dend = min(D, d + I.los[i]);
    int g = I.gender[i], a = I.age[i];
    for (int dd = d; dd < dend; dd++) {
      long long h0 = 0, h1 = 0;
      dc -= rdCost(r, dd, h0);
      int k = r * D + dd;
      rdCnt[k]++; rdG[2 * k + g]++; rdAge[k * A + a]++; rdList[k].push_back(i);
      dc += rdCost(r, dd, h1); dh += h1 - h0;
    }
    int s0 = d * 3, s1 = dend * 3;
    const auto& W = I.wl[i]; const auto& K = I.sk[i];
    int* pc = &pnc[i * N];
    for (int s = s0; s < s1; s++) {
      int kk = s - s0;
      int n = nurse[r * S + s];
      dc -= rsCost(r, s) + neCost(n, s);
      rsSk[(r * S + s) * L + K[kk]]++; rsWl[r * S + s] += W[kk]; nload[n * S + s] += W[kk];
      dc += rsCost(r, s) + neCost(n, s);
      if (pc[n]++ == 0) pdist[i]++;
    }
    dc += (long long)I.wCont * pdist[i];
    if (i < P) {
      long long h0 = 0, h1 = 0;
      dc -= unschedCost(i, h0);
      dc += (long long)I.wDel * (d - I.rel[i]);
      int sg = I.surg[i];
      dc -= sdCost(sg, d, h0) + otCost(t, d, h0);
      int k = sg * D + d;
      sdLoad[k] += I.dur[i];
      if (sdt[k * T + t]++ == 0) sdDist[k]++;
      otLoad[t * D + d] += I.dur[i]; otCnt[t * D + d]++;
      dc += sdCost(sg, d, h1) + otCost(t, d, h1);
      dh += h1 - h0;
    }
    cost += dc; hard += dh;
  }
  void remove(int i) {
    long long dc = 0, dh = 0;
    int d = adm[i], r = rm[i], t = ot[i];
    int dend = min(D, d + I.los[i]);
    int g = I.gender[i], a = I.age[i];
    for (int dd = d; dd < dend; dd++) {
      long long h0 = 0, h1 = 0;
      dc -= rdCost(r, dd, h0);
      int k = r * D + dd;
      rdCnt[k]--; rdG[2 * k + g]--; rdAge[k * A + a]--;
      auto& lst = rdList[k];
      for (size_t q = 0; q < lst.size(); q++) if (lst[q] == i) { lst[q] = lst.back(); lst.pop_back(); break; }
      dc += rdCost(r, dd, h1); dh += h1 - h0;
    }
    int s0 = d * 3, s1 = dend * 3;
    const auto& W = I.wl[i]; const auto& K = I.sk[i];
    int* pc = &pnc[i * N];
    dc -= (long long)I.wCont * pdist[i];
    for (int s = s0; s < s1; s++) {
      int kk = s - s0;
      int n = nurse[r * S + s];
      dc -= rsCost(r, s) + neCost(n, s);
      rsSk[(r * S + s) * L + K[kk]]--; rsWl[r * S + s] -= W[kk]; nload[n * S + s] -= W[kk];
      dc += rsCost(r, s) + neCost(n, s);
      pc[n] = 0;
    }
    pdist[i] = 0;
    if (i < P) {
      long long h0 = 0, h1 = 0;
      dc += unschedCost(i, h1);
      dc -= (long long)I.wDel * (d - I.rel[i]);
      int sg = I.surg[i];
      dc -= sdCost(sg, d, h0) + otCost(t, d, h0);
      int k = sg * D + d;
      sdLoad[k] -= I.dur[i];
      if (--sdt[k * T + t] == 0) sdDist[k]--;
      otLoad[t * D + d] -= I.dur[i]; otCnt[t * D + d]--;
      dc += sdCost(sg, d, h1) + otCost(t, d, h1);
      dh += h1 - h0;
    }
    adm[i] = -1; rm[i] = -1; ot[i] = -1;
    cost += dc; hard += dh;
  }
  // set nurse for room-shift (nurse must already be non -1 everywhere after init)
  void setNurse(int r, int s, int nn) {
    int k = r * S + s; int on = nurse[k];
    if (on == nn) return;
    long long dc = 0;
    dc -= rsCost(r, s) + neCost(on, s) + neCost(nn, s);
    int w = rsWl[k];
    nload[on * S + s] -= w; nload[nn * S + s] += w;
    nurse[k] = nn;
    dc += rsCost(r, s) + neCost(on, s) + neCost(nn, s);
    for (int i : rdList[r * D + s / 3]) {
      int* pc = &pnc[i * N];
      if (--pc[on] == 0) { pdist[i]--; dc -= I.wCont; }
      if (pc[nn]++ == 0) { pdist[i]++; dc += I.wCont; }
    }
    cost += dc;
  }
  void initNurses(RNG& rng) {
    for (int r = 0; r < R; r++) for (int s = 0; s < S; s++) {
      auto& w = I.working[s];
      nurse[r * S + s] = w.empty() ? 0 : w[rng(w.size())];
    }
  }
};

struct Best {
  mutex mx; long long cost = LLONG_MAX; State st; bool has = false;
};
Best GB;

void writeSolution(const State& st, const string& fn) {
  json out; out["patients"] = json::array(); out["nurses"] = json::array();
  for (int i = 0; i < I.P; i++) {
    json p; p["id"] = I.personId[i];
    if (st.adm[i] < 0) p["admission_day"] = "none";
    else { p["admission_day"] = st.adm[i]; p["room"] = I.roomId[st.rm[i]]; p["operating_theater"] = I.otId[st.ot[i]]; }
    out["patients"].push_back(p);
  }
  for (int n = 0; n < I.N; n++) {
    json nj; nj["id"] = I.nurseId[n]; nj["assignments"] = json::array();
    for (int s = 0; s < I.S; s++) if (I.nmax[n][s] >= 0) {
      json a; a["day"] = s / 3; a["shift"] = I.shiftNames[s % 3]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (st.nurse[r * I.S + s] == n) a["rooms"].push_back(I.roomId[r]);
      nj["assignments"].push_back(a);
    }
    out["nurses"].push_back(nj);
  }
  ofstream os(fn); os << out.dump(1) << endl;
}

Best GANY;
void offerAny(const State& st) {
  lock_guard<mutex> lk(GANY.mx);
  if (st.cost < GANY.cost) { GANY.cost = st.cost; GANY.st = st; GANY.has = true; }
}
void offerBest(const State& st) {
  lock_guard<mutex> lk(GB.mx);
  if (st.cost < GB.cost) { GB.cost = st.cost; GB.st = st; GB.has = true; }
}

vector<vector<int>> surgPat;
int pickRoom(const State& st, int i, int d, RNG& rng) {
  int best = -1, c = 0; int dend = min(I.D, d + I.los[i]); int g = I.gender[i];
  for (int r : I.compat[i]) {
    if (r == st.rm[i]) continue;
    bool ok = true;
    for (int dd = d; dd < dend && ok; dd++) {
      int k = r * I.D + dd;
      if (st.rdCnt[k] >= I.cap[r] || st.rdG[2 * k + 1 - g] > 0) ok = false;
    }
    if (ok && rng(++c) == 0) best = r;
  }
  if (best < 0) best = I.compat[i][rng(I.compat[i].size())];
  return best;
}
int pickDay(const State& st, int i, RNG& rng) {
  int sg = I.surg[i]; int best = -1, c = 0;
  int hi = min(I.last[i], I.D - 1);
  for (int d = I.rel[i]; d <= hi; d++)
    if (st.sdLoad[sg * I.D + d] + I.dur[i] <= I.surgMax[sg][d] && d != st.adm[i] && rng(++c) == 0) best = d;
  if (best < 0) best = I.rel[i] + rng(I.last[i] - I.rel[i] + 1);
  return best;
}
int smartOT(const State& st, int i, int d, RNG& rng) {
  int sg = I.surg[i]; int best = -1, bc = -1, cnt = 0;
  for (int t = 0; t < I.T; t++) {
    int k = t * I.D + d;
    int c;
    bool fits = st.otLoad[k] + I.dur[i] <= I.otAvail[t][d];
    if (!fits) c = 0;
    else if (st.sdt[(sg * I.D + d) * I.T + t] > 0) c = 3;
    else if (st.otCnt[k] > 0) c = 2;
    else c = 1;
    if (c > bc) { bc = c; best = t; cnt = 1; }
    else if (c == bc && rng(++cnt) == 0) best = t;
  }
  return best;
}

// best insertion of patient i; returns whether inserted
bool bestInsert(State& st, int i, RNG& rng, bool onlyIfImproves) {
  long long base = st.cost;
  long long bestc = LLONG_MAX; int bd = -1, br = -1, bt = -1;
  for (int d = I.rel[i]; d <= I.last[i] && d < I.D; d++)
    for (int r : I.compat[i]) {
      // choose OT: prefer one already open with enough room
      for (int t = 0; t < I.T; t++) {
        st.add(i, d, r, t);
        long long c = st.cost + (long long)(rng(3));
        st.remove(i);
        if (c < bestc) { bestc = c; bd = d; br = r; bt = t; }
      }
    }
  if (bd < 0) return false;
  if (onlyIfImproves && bestc >= base) return false;
  st.add(i, bd, br, bt);
  return true;
}

void worker(int tid, uint64_t seed, double tlimit) {
  RNG rng(seed);
  State st; st.hw = HW; st.init();
  st.initNurses(rng);
  for (int i = I.P; i < I.PO; i++) st.add(i, 0, I.occRoom[i], -1);
  // construction
  vector<int> ord(I.P); iota(ord.begin(), ord.end(), 0);
  for (int i = I.P - 1; i > 0; i--) swap(ord[i], ord[rng(i + 1)]);
  stable_sort(ord.begin(), ord.end(), [&](int a, int b) {
    if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b];
    if (I.mand[a]) return I.last[a] - I.rel[a] < I.last[b] - I.rel[b];
    return false; });
  for (int i : ord) {
    if (elapsed() > tlimit * 0.3) break;
    bestInsert(st, i, rng, !I.mand[i]);
  }
  if (tid == 0) fprintf(stderr, "construct: cost %lld hard %lld t=%.1f\n", st.cost, st.hard, elapsed());
  if (st.hard == 0) offerBest(st);

  // SA
  double T0 = getenv("T0") ? atof(getenv("T0")) : 10, T1 = getenv("T1") ? atof(getenv("T1")) : 0.15;
  double tstart = elapsed();
  double T = T0;
  long long it = 0;
  int syncIdx = 0; double syncPts[3] = {0.4, 0.7, 0.9};
  vector<int> scheduledList;
  long long bestLocal = st.hard == 0 ? st.cost : LLONG_MAX;
  struct NC { int r, s, n; };
  vector<NC> undoN;
  while (true) {
    if ((it & 1023) == 0) {
      if ((it & 65535) == 0) {
        if (st.hard > 0) st.setHW(min<long long>(st.hw * 11 / 10 + 1, 20000));
        else if (st.hw > HW) st.setHW(max<long long>(HW, st.hw * 10 / 11));
      }
      double e = elapsed();
      if (e > tlimit) break;
      double frac = (e - tstart) / max(1e-9, tlimit - tstart);
      if (syncIdx < 3 && frac > syncPts[syncIdx]) {
        syncIdx++;
        lock_guard<mutex> lk(GB.mx);
        if (GB.has && GB.cost < bestLocal) { long long h = st.hw; st = GB.st; st.setHW(h); bestLocal = GB.cost; }
      }
      T = T0 * pow(T1 / T0, frac);
    }
    it++;
    long long before = st.cost;
    int mv = rng(100);
    if (mv < 45) {
      // patient move
      int i = rng(I.P);
      if (st.hard > 0 && rng(2)) {
        int pick = -1, c = 0;
        int SG = I.surgMax.size();
        for (int sg = 0; sg < SG; sg++) for (int d = 0; d < I.D; d++)
          if (st.sdLoad[sg * I.D + d] > I.surgMax[sg][d])
            for (int j : surgPat[sg]) if (st.adm[j] == d && rng(++c) == 0) pick = j;
        for (int t = 0; t < I.T; t++) for (int d = 0; d < I.D; d++)
          if (st.otLoad[t * I.D + d] > I.otAvail[t][d])
            for (int j = 0; j < I.P; j++) if (st.adm[j] == d && st.ot[j] == t && rng(++c) == 0) pick = j;
        for (int r = 0; r < I.R; r++) for (int d = 0; d < I.D; d++) {
          int k = r * I.D + d;
          if (st.rdCnt[k] > I.cap[r] || (st.rdG[2 * k] > 0 && st.rdG[2 * k + 1] > 0))
            for (int j : st.rdList[k]) if (j < I.P && rng(++c) == 0) pick = j;
        }
        for (int j = 0; j < I.P; j++) if (I.mand[j] && st.adm[j] < 0) { c += 20; if (rng(c) < 20) pick = j; }
        if (pick >= 0) i = pick;
      }
      int od = st.adm[i], orr = st.rm[i], oot = st.ot[i];
      if (od < 0 && !I.mand[i]) {
        int d = I.rel[i] + rng(I.last[i] - I.rel[i] + 1);
        if (d >= I.D) continue;
        int r = rng(2) ? pickRoom(st, i, d, rng) : I.compat[i][rng(I.compat[i].size())];
        int t = rng(2) ? smartOT(st, i, d, rng) : rng(I.T);
        st.add(i, d, r, t);
        long long delta = st.cost - before;
        if (delta <= 0 || rng.unif() < exp(-delta / T)) {} else st.remove(i);
      } else {
        int k = rng(10);
        if (od < 0) k = 8;
        if (k == 0 && (!I.mand[i] || st.hard > 0)) {
          st.remove(i);
          long long delta = st.cost - before;
          if (delta <= 0 || rng.unif() < exp(-delta / T)) {} else st.add(i, od, orr, oot);
          continue;
        }
        int d = od, r = orr, t = oot;
        if (k <= 3) d = rng(2) ? pickDay(st, i, rng) : I.rel[i] + rng(I.last[i] - I.rel[i] + 1);
        else if (k <= 6) r = rng(2) ? pickRoom(st, i, d, rng) : I.compat[i][rng(I.compat[i].size())];
        else if (k <= 7) t = rng(I.T);
        else { d = I.rel[i] + rng(I.last[i] - I.rel[i] + 1); if (d >= I.D) continue; r = rng(2) ? pickRoom(st, i, d, rng) : I.compat[i][rng(I.compat[i].size())]; if (rng(2)) t = rng(I.T); }
        if (d >= I.D) continue;
        if (d != od && rng(4) != 0) t = smartOT(st, i, d, rng);
        if (t < 0) t = smartOT(st, i, d, rng);
        if (d == od && r == orr && t == oot) continue;
        if (od >= 0) st.remove(i);
        st.add(i, d, r, t);
        // ejection if over capacity
        int ej = -1, ejr = -1;
        if (rng(2)) {
          int dend = min(I.D, d + I.los[i]);
          for (int dd = d; dd < dend; dd++) if (st.rdCnt[r * I.D + dd] > I.cap[r]) {
            auto& lst = st.rdList[r * I.D + dd];
            int j = lst[rng(lst.size())];
            if (j == i || j >= I.P) break;
            int r2 = I.compat[j][rng(I.compat[j].size())];
            if (r2 == r) break;
            ej = j; ejr = r;
            int dj = st.adm[j], tj = st.ot[j];
            st.remove(j); st.add(j, dj, r2, tj);
            break;
          }
        }
        // surgeon overtime ejection
        int sj = -1, sjd = -1, sjr = -1, sjt = -1;
        {
          int sg = I.surg[i];
          if (st.sdLoad[sg * I.D + d] > I.surgMax[sg][d]) {
            auto& cand = surgPat[sg];
            int c = 0;
            for (int j : cand) if (j != i && st.adm[j] == d && rng(++c) == 0) sj = j;
            if (sj >= 0) {
              sjd = st.adm[sj]; sjr = st.rm[sj]; sjt = st.ot[sj];
              st.remove(sj);
              if (I.mand[sj] || rng(2)) {
                int nd = pickDay(st, sj, rng);
                if (nd < I.D) {
                  int nr = I.isCompat[sj][sjr] ? sjr : I.compat[sj][rng(I.compat[sj].size())];
                  st.add(sj, nd, nr, smartOT(st, sj, nd, rng));
                } else st.add(sj, sjd, sjr, sjt);
              }
            }
          }
        }
        long long delta = st.cost - before;
        if (delta <= 0 || rng.unif() < exp(-delta / T)) {} else {
          if (sj >= 0) { if (st.adm[sj] >= 0) st.remove(sj); st.add(sj, sjd, sjr, sjt); }
          if (ej >= 0) { int dj = st.adm[ej], tj = st.ot[ej]; st.remove(ej); st.add(ej, dj, ejr, tj); }
          st.remove(i); if (od >= 0) st.add(i, od, orr, oot);
        }
      }
    } else if (mv < 55) {
      // swap two patients (rooms, or days)
      int i = rng(I.P), j = rng(I.P);
      bool sameSurg = rng(3) == 0;
      if (st.hard > 0 && rng(2)) {
        int c = 0, SG = I.surgMax.size();
        for (int sg = 0; sg < SG; sg++) for (int d = 0; d < I.D; d++)
          if (st.sdLoad[sg * I.D + d] > I.surgMax[sg][d])
            for (int q : surgPat[sg]) if (st.adm[q] == d && rng(++c) == 0) i = q;
        if (c > 0) sameSurg = true;
      }
      if (sameSurg) { auto& sp = surgPat[I.surg[i]]; j = sp[rng(sp.size())]; }
      if (i == j || st.adm[i] < 0 || st.adm[j] < 0) continue;
      int di = st.adm[i], ri = st.rm[i], ti = st.ot[i], dj = st.adm[j], rj = st.rm[j], tj = st.ot[j];
      if (!sameSurg && rng(2)) {
        if (ri == rj || !I.isCompat[i][rj] || !I.isCompat[j][ri]) continue;
        st.remove(i); st.remove(j); st.add(i, di, rj, ti); st.add(j, dj, ri, tj);
      } else {
        if (di == dj || dj < I.rel[i] || dj > I.last[i] || di < I.rel[j] || di > I.last[j]) continue;
        st.remove(i); st.remove(j); st.add(i, dj, ri, tj); st.add(j, di, rj, ti);
      }
      long long delta = st.cost - before;
      if (delta <= 0 || rng.unif() < exp(-delta / T)) {} else { st.remove(i); st.remove(j); st.add(i, di, ri, ti); st.add(j, dj, rj, tj); }
    } else if (mv < 60) {
      // swap scheduled optional with unscheduled
      int i = rng(I.P), j = rng(I.P);
      if (st.adm[i] < 0 || st.adm[j] >= 0 || I.mand[i]) continue;
      int di = st.adm[i], ri = st.rm[i], ti = st.ot[i];
      int d = min(max(di, I.rel[j]), I.last[j]);
      if (rng(2)) d = I.rel[j] + rng(I.last[j] - I.rel[j] + 1);
      if (d >= I.D) continue;
      int r = I.isCompat[j][ri] ? ri : I.compat[j][rng(I.compat[j].size())];
      st.remove(i); st.add(j, d, r, ti);
      long long delta = st.cost - before;
      if (delta <= 0 || rng.unif() < exp(-delta / T)) {} else { st.remove(j); st.add(i, di, ri, ti); }
    } else {
      // nurse moves
      undoN.clear();
      int r = rng(I.R), s = rng(I.S);
      if (st.rdCnt[r * I.D + s / 3] == 0) { continue; }
      auto& w = I.working[s];
      if (w.size() <= 1) continue;
      int k = rng(10);
      if (k < 4) {
        int nn = w[rng(w.size())];
        if (rng(2)) {
          int s2 = s + (rng(2) ? 3 : -3);
          if (s2 >= 0 && s2 < I.S) { int c2 = st.nurse[r * I.S + s2]; if (I.nmax[c2][s] >= 0) nn = c2; }
        }
        if (nn == st.nurse[r * I.S + s]) continue;
        undoN.push_back({r, s, st.nurse[r * I.S + s]});
        st.setNurse(r, s, nn);
      } else if (k < 7) {
        int r2 = rng(I.R);
        int n1 = st.nurse[r * I.S + s], n2 = st.nurse[r2 * I.S + s];
        if (r2 == r || n1 == n2) continue;
        undoN.push_back({r, s, n1}); undoN.push_back({r2, s, n2});
        st.setNurse(r, s, n2); st.setNurse(r2, s, n1);
      } else {
        // block: assign nurse to room for a run of shifts
        int nn = (rng(2) ? st.nurse[r * I.S + s] : w[rng(w.size())]);
        int len = 1 + rng(8);
        int dir = rng(2) ? 1 : -1;
        for (int q = 0, ss = s; q < len && ss >= 0 && ss < I.S; ss += dir) {
          if (I.nmax[nn][ss] < 0) continue;
          q++;
          if (st.nurse[r * I.S + ss] != nn) { undoN.push_back({r, ss, st.nurse[r * I.S + ss]}); st.setNurse(r, ss, nn); }
        }
        if (undoN.empty()) continue;
      }
      long long delta = st.cost - before;
      if (delta <= 0 || rng.unif() < exp(-delta / T)) {} else {
        for (int q = undoN.size() - 1; q >= 0; q--) st.setNurse(undoN[q].r, undoN[q].s, undoN[q].n);
      }
    }
    if (st.hard == 0 && st.cost < bestLocal) {
      bestLocal = st.cost;
      offerBest(st);
    }
  }
  if (!GB.has) offerAny(st);
  fprintf(stderr, "thread %d: iters %lld final %lld best %lld\n", tid, it, st.cost, bestLocal);
}

int main(int argc, char** argv) {
  T_START = chrono::steady_clock::now();
  if (argc < 4) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  string inst = argv[1], sol = argv[2];
  double tl = atof(argv[3]);
  uint64_t seed = argc > 4 ? atoll(argv[4]) : 1;
  readInstance(inst);
  surgPat.assign(I.surgMax.size(), {});
  for (int i = 0; i < I.P; i++) surgPat[I.surg[i]].push_back(i);
  if (getenv("HW")) HW = atoll(getenv("HW"));
  double tlimit = tl - 1.0 - 0.002 * tl;
  if (tlimit < 0.5) tlimit = tl * 0.5;
  int nth = getenv("NTH") ? atoi(getenv("NTH")) : 4;
  vector<thread> th;
  for (int t = 0; t < nth; t++) th.emplace_back(worker, t, seed * 1000 + t, tlimit);
  for (auto& t : th) t.join();
  if (GB.has) {
    fprintf(stderr, "best cost %lld\n", GB.cost);
    writeSolution(GB.st, sol);
  } else { fprintf(stderr, "no feasible solution found\n"); if (GANY.has) writeSolution(GANY.st, sol); }
  return 0;
}
