// IHTP solver: greedy construction + simulated annealing (multi-threaded)
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

struct Inst {
  int D, S, L, A, G;  // days, shifts/day, skill levels, age groups, total shifts
  long long W[9];
  int R, T, NS, N, P, O, NP;  // rooms, OTs, surgeons, nurses, patients, occupants, persons
  vector<string> shiftNames, roomId, otId, nurseId, patId;
  vector<int> roomCap;
  vector<vector<int>> otAvail, surgMax;
  vector<int> nurseSkill;
  vector<vector<int>> nurseMax;  // [n][g] -1 if not working
  vector<vector<int>> workingAt; // [g] -> nurses
  // persons: [0,O) occupants, [O,O+P) patients
  vector<int> gender, age, los, rel, due, dur, surg, mand, fixRoom;
  vector<vector<int>> wl, sk;
  vector<vector<char>> incompat;  // [person][room]
};
Inst I;

static int findIdx(const vector<string>& v, const string& s) {
  for (size_t i = 0; i < v.size(); i++) if (v[i] == s) return i;
  return -1;
}

void load(const string& fn) {
  ifstream f(fn); json j; f >> j;
  I.D = j["days"]; I.L = j["skill_levels"];
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  I.S = I.shiftNames.size(); I.G = I.D * I.S;
  vector<string> ages; for (auto& a : j["age_groups"]) ages.push_back(a);
  I.A = ages.size();
  auto& w = j["weights"];
  I.W[0] = w["room_mixed_age"]; I.W[1] = w["room_nurse_skill"]; I.W[2] = w["continuity_of_care"];
  I.W[3] = w["nurse_eccessive_workload"]; I.W[4] = w["open_operating_theater"]; I.W[5] = w["surgeon_transfer"];
  I.W[6] = w["patient_delay"]; I.W[7] = w["unscheduled_optional"]; I.W[8] = 1000000;
  vector<string> surgId;
  for (auto& s : j["surgeons"]) { surgId.push_back(s["id"]); vector<int> m; for (auto& x : s["max_surgery_time"]) m.push_back(x); I.surgMax.push_back(m); }
  I.NS = surgId.size();
  for (auto& t : j["operating_theaters"]) { I.otId.push_back(t["id"]); vector<int> m; for (auto& x : t["availability"]) m.push_back(x); I.otAvail.push_back(m); }
  I.T = I.otId.size();
  for (auto& r : j["rooms"]) { I.roomId.push_back(r["id"]); I.roomCap.push_back(r["capacity"]); }
  I.R = I.roomId.size();
  I.workingAt.assign(I.G, {});
  for (auto& n : j["nurses"]) {
    int id = I.nurseId.size(); I.nurseId.push_back(n["id"]); I.nurseSkill.push_back(n["skill_level"]);
    vector<int> mx(I.G, -1);
    for (auto& ws : n["working_shifts"]) { int g = (int)ws["day"] * I.S + findIdx(I.shiftNames, ws["shift"]); mx[g] = ws["max_load"]; I.workingAt[g].push_back(id); }
    I.nurseMax.push_back(mx);
  }
  I.N = I.nurseId.size();
  auto addPerson = [&](json& p, bool occ) {
    I.gender.push_back(p["gender"] == "A" ? 0 : 1);
    I.age.push_back(findIdx(ages, p["age_group"]));
    I.los.push_back(p["length_of_stay"]);
    vector<int> a, b; for (auto& x : p["workload_produced"]) a.push_back(x); for (auto& x : p["skill_level_required"]) b.push_back(x);
    I.wl.push_back(a); I.sk.push_back(b);
    vector<char> inc(I.R, 0);
    if (occ) {
      I.patId.push_back(p["id"]); I.rel.push_back(0); I.due.push_back(0); I.dur.push_back(0); I.surg.push_back(-1); I.mand.push_back(1);
      I.fixRoom.push_back(findIdx(I.roomId, p["room_id"]));
    } else {
      I.patId.push_back(p["id"]); I.rel.push_back(p["surgery_release_day"]);
      bool m = p["mandatory"]; I.mand.push_back(m);
      I.due.push_back(m ? (int)p["surgery_due_day"] : I.D - 1);
      I.dur.push_back(p["surgery_duration"]); I.surg.push_back(findIdx(surgId, p["surgeon_id"]));
      I.fixRoom.push_back(-1);
      if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
        for (auto& r : p["incompatible_room_ids"]) inc[findIdx(I.roomId, r)] = 1;
    }
    I.incompat.push_back(inc);
  };
  for (auto& p : j["occupants"]) addPerson(p, true);
  I.O = j["occupants"].size();
  for (auto& p : j["patients"]) addPerson(p, false);
  I.P = j["patients"].size(); I.NP = I.O + I.P;
}

static inline int mx0(int x) { return x > 0 ? x : 0; }

struct State {
  vector<int> adm, room, ot;  // per person; adm=-1 unscheduled
  vector<int> nurseOf;        // [r*G+g]
  vector<int> rdCnt, rdGen, rdAge;  // [r*D+d], gen [*2], age [*A]
  vector<vector<int>> rdList;
  vector<int> rsLoad, rsSk;   // [r*G+g], sk [*L]
  vector<int> nLoad;          // [n*G+g]
  vector<short> nc;           // [person*N+n]
  vector<int> surgLoad, otLoad, otCnt, sot, sDist;  // surg [s*D+d], ot [t*D+d], sot [(s*D+d)*T+t]
  long long comp[9];

  void init() {
    adm.assign(I.NP, -1); room.assign(I.NP, -1); ot.assign(I.NP, -1);
    nurseOf.assign(I.R * I.G, -1);
    rdCnt.assign(I.R * I.D, 0); rdGen.assign(I.R * I.D * 2, 0); rdAge.assign(I.R * I.D * I.A, 0);
    rdList.assign(I.R * I.D, {});
    rsLoad.assign(I.R * I.G, 0); rsSk.assign(I.R * I.G * I.L, 0);
    nLoad.assign(I.N * I.G, 0); nc.assign((size_t)I.NP * I.N, 0);
    surgLoad.assign(I.NS * I.D, 0); otLoad.assign(I.T * I.D, 0); otCnt.assign(I.T * I.D, 0);
    sot.assign(I.NS * I.D * I.T, 0); sDist.assign(I.NS * I.D, 0);
    for (int i = 0; i < 9; i++) comp[i] = 0;
    comp[7] = 0;
    for (int p = I.O; p < I.NP; p++) { if (!I.mand[p]) comp[7]++; else comp[8]++; }
  }
  long long cost() const { long long c = 0; for (int i = 0; i < 9; i++) c += comp[i] * I.W[i]; return c; }
  inline int ageTerm(int rd) const {
    if (!rdCnt[rd]) return 0;
    const int* a = &rdAge[rd * I.A]; int lo = 0, hi = I.A - 1;
    while (!a[lo]) lo++;
    while (!a[hi]) hi--;
    return hi - lo;
  }
  inline int skillTerm(int rg, int L) const {
    const int* c = &rsSk[rg * I.L]; int s = 0;
    for (int l = L + 1; l < I.L; l++) s += c[l] * (l - L);
    return s;
  }
  inline int excess(int n, int g) const { return mx0(nLoad[n * I.G + g] - I.nurseMax[n][g]); }

  bool canAdd(int p, int a, int r, int t) const {
    if (I.incompat[p][r]) return false;
    int s = I.surg[p];
    if (surgLoad[s * I.D + a] + I.dur[p] > I.surgMax[s][a]) return false;
    if (otLoad[t * I.D + a] + I.dur[p] > I.otAvail[t][a]) return false;
    int e = min(I.D, a + I.los[p]); int og = 1 - I.gender[p];
    for (int d = a; d < e; d++) {
      int rd = r * I.D + d;
      if (rdCnt[rd] >= I.roomCap[r]) return false;
      if (rdGen[rd * 2 + og]) return false;
    }
    return true;
  }
  // sign=+1 add, -1 remove
  void apply(int p, int a, int r, int t, int sign) {
    int e = min(I.D, a + I.los[p]);
    for (int d = a; d < e; d++) {
      int rd = r * I.D + d;
      comp[0] -= ageTerm(rd);
      rdCnt[rd] += sign; rdGen[rd * 2 + I.gender[p]] += sign; rdAge[rd * I.A + I.age[p]] += sign;
      comp[0] += ageTerm(rd);
      auto& lst = rdList[rd];
      if (sign > 0) lst.push_back(p);
      else { for (size_t i = 0; i < lst.size(); i++) if (lst[i] == p) { lst[i] = lst.back(); lst.pop_back(); break; } }
      for (int s = 0; s < I.S; s++) {
        int g = d * I.S + s, rg = r * I.G + g, k = (d - a) * I.S + s;
        int n = nurseOf[rg];
        int req = I.sk[p][k], w = I.wl[p][k];
        rsSk[rg * I.L + req] += sign; rsLoad[rg] += sign * w;
        if (n >= 0) {
          comp[1] += sign * mx0(req - I.nurseSkill[n]);
          comp[3] -= excess(n, g); nLoad[n * I.G + g] += sign * w; comp[3] += excess(n, g);
          short& c = nc[(size_t)p * I.N + n];
          if (sign > 0) { if (c++ == 0) comp[2]++; }
          else { if (--c == 0) comp[2]--; }
        }
      }
    }
    if (p >= I.O) {
      int s = I.surg[p];
      surgLoad[s * I.D + a] += sign * I.dur[p]; otLoad[t * I.D + a] += sign * I.dur[p];
      int& oc = otCnt[t * I.D + a];
      if (sign > 0) { if (oc++ == 0) comp[4]++; } else { if (--oc == 0) comp[4]--; }
      int sd = s * I.D + a; int& so = sot[sd * I.T + t];
      comp[5] -= mx0(sDist[sd] - 1);
      if (sign > 0) { if (so++ == 0) sDist[sd]++; } else { if (--so == 0) sDist[sd]--; }
      comp[5] += mx0(sDist[sd] - 1);
      comp[6] += sign * (a - I.rel[p]);
      if (!I.mand[p]) comp[7] -= sign; else comp[8] -= sign;
    }
    if (sign > 0) { adm[p] = a; room[p] = r; ot[p] = t; } else { adm[p] = -1; room[p] = -1; ot[p] = -1; }
  }
  void setNurse(int r, int g, int n2) {
    int rg = r * I.G + g; int n1 = nurseOf[rg];
    if (n1 == n2) return;
    int d = g / I.S;
    auto& lst = rdList[r * I.D + d];
    if (n1 >= 0) {
      comp[1] -= skillTerm(rg, I.nurseSkill[n1]);
      comp[3] -= excess(n1, g); nLoad[n1 * I.G + g] -= rsLoad[rg]; comp[3] += excess(n1, g);
      for (int p : lst) if (--nc[(size_t)p * I.N + n1] == 0) comp[2]--;
    }
    nurseOf[rg] = n2;
    if (n2 >= 0) {
      comp[1] += skillTerm(rg, I.nurseSkill[n2]);
      comp[3] -= excess(n2, g); nLoad[n2 * I.G + g] += rsLoad[rg]; comp[3] += excess(n2, g);
      for (int p : lst) if (nc[(size_t)p * I.N + n2]++ == 0) comp[2]++;
    }
  }
};

chrono::steady_clock::time_point T0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

mutex mtx;
long long bestCost = LLONG_MAX;
State bestState;
bool haveBest = false;

void offer(const State& s) {
  lock_guard<mutex> lk(mtx);
  if (s.comp[8] == 0 && s.cost() < bestCost) { bestCost = s.cost(); bestState = s; haveBest = true; }
}

bool construct(State& st, mt19937& rng) {
  st.init();
  for (int p = 0; p < I.O; p++) st.apply(p, 0, I.fixRoom[p], -1, +1);
  // nurses: random working nurse
  for (int r = 0; r < I.R; r++) for (int g = 0; g < I.G; g++) {
    auto& w = I.workingAt[g];
    if (!w.empty()) st.setNurse(r, g, w[rng() % w.size()]);
  }
  vector<int> order;
  for (int p = I.O; p < I.NP; p++) if (I.mand[p]) order.push_back(p);
  shuffle(order.begin(), order.end(), rng);
  stable_sort(order.begin(), order.end(), [](int a, int b) { return I.due[a] - I.rel[a] < I.due[b] - I.rel[b]; });
  for (int p : order) {
    long long bc = LLONG_MAX; int ba = -1, br = -1, bt = -1;
    for (int a = I.rel[p]; a <= I.due[p]; a++) for (int r = 0; r < I.R; r++) for (int t = 0; t < I.T; t++) {
      if (!st.canAdd(p, a, r, t)) continue;
      long long c0 = st.cost(); st.apply(p, a, r, t, +1); long long c = st.cost() - c0 + (rng() % 3); st.apply(p, a, r, t, -1);
      if (c < bc) { bc = c; ba = a; br = r; bt = t; }
    }
    if (ba < 0) continue;
    st.apply(p, ba, br, bt, +1);
  }
  return true;
}

void writeSol(const State& st, const string& fn) {
  json out; out["patients"] = json::array();
  for (int p = I.O; p < I.NP; p++) {
    json jp; jp["id"] = I.patId[p];
    if (st.adm[p] < 0) jp["admission_day"] = "none";
    else { jp["admission_day"] = st.adm[p]; jp["room"] = I.roomId[st.room[p]]; jp["operating_theater"] = I.otId[st.ot[p]]; }
    out["patients"].push_back(jp);
  }
  out["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json jn; jn["id"] = I.nurseId[n]; jn["assignments"] = json::array();
    for (int g = 0; g < I.G; g++) if (I.nurseMax[n][g] >= 0) {
      json ja; ja["day"] = g / I.S; ja["shift"] = I.shiftNames[g % I.S]; ja["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (st.nurseOf[r * I.G + g] == n && st.rdCnt[r * I.D + g / I.S] > 0) ja["rooms"].push_back(I.roomId[r]);
      jn["assignments"].push_back(ja);
    }
    out["nurses"].push_back(jn);
  }
  ofstream f(fn); f << out.dump(1);
}

double timeLimit;

void worker(int tid, unsigned seed) {
  mt19937 rng(seed * 7919 + tid * 104729 + 1);
  State st;
  int tries = 0;
  while (!construct(st, rng)) { if (++tries > 50 || elapsed() > timeLimit) return; }
  offer(st);
  long long cur = st.cost();
  double Tstart = getenv("TS") ? atof(getenv("TS")) : 100.0, Tend = getenv("TE") ? atof(getenv("TE")) : 0.2;
  { static const double mult[4] = {1.0, 0.6, 1.0, 1.6}; Tstart *= mult[tid % 4]; }
  double t0 = elapsed(), span = max(0.1, timeLimit - t0);
  double T = Tstart;
  long long it = 0;
  long long localBest = cur;
  uniform_real_distribution<double> U(0, 1);
  vector<int> patients; for (int p = I.O; p < I.NP; p++) patients.push_back(p);
  vector<pair<int,int>> chg;
  bool useSync = getenv("SYNC") ? atoi(getenv("SYNC")) : 0; int syncIdx = 0; double syncF[3] = {0.2, 0.5, 0.8};
  vector<array<int,4>> ej, re; vector<int> cand;
  auto accept = [&](long long delta) { return delta <= 0 || U(rng) < exp(-delta / T); };
  while (true) {
    if ((it & 1023) == 0) {
      double e = elapsed();
      if (e > timeLimit) break;
      double frac = (e - t0) / span;
      T = Tstart * pow(Tend / Tstart, frac);
      if (syncIdx < 3 && frac >= syncF[syncIdx]) {
        syncIdx++;
        lock_guard<mutex> lk(mtx);
        if (haveBest && bestCost < cur && (useSync || st.comp[8] > 0)) { st = bestState; cur = st.cost(); localBest = min(localBest, cur); }
      }
    }
    it++;
    int mv = rng() % 100;
    if (mv < (st.comp[8] > 0 ? 20 : 3)) {
      // eject-and-insert: place an unscheduled patient, ejecting blockers, then try to reinsert them
      int q = -1;
      for (int tr = 0; tr < 10; tr++) { int x = I.O + rng() % I.P; if (st.adm[x] < 0) { q = x; break; } }
      if (q < 0) continue;
      int a = I.rel[q] + rng() % (I.due[q] - I.rel[q] + 1);
      int r = rng() % I.R, t = rng() % I.T;
      if (I.incompat[q][r]) continue;
      ej.clear();
      bool ok = true;
      auto eject = [&](int p) { ej.push_back({p, st.adm[p], st.room[p], st.ot[p]}); st.apply(p, st.adm[p], st.room[p], st.ot[p], -1); };
      int e = min(I.D, a + I.los[q]); int og = 1 - I.gender[q];
      for (int d = a; d < e && ok; d++) {
        int rd = r * I.D + d;
        while (ok && (st.rdGen[rd * 2 + og] > 0 || st.rdCnt[rd] >= I.roomCap[r])) {
          cand.clear();
          bool gc = st.rdGen[rd * 2 + og] > 0;
          for (int p : st.rdList[rd]) if (p >= I.O && (!gc || I.gender[p] == og)) cand.push_back(p);
          if (cand.empty()) { ok = false; break; }
          eject(cand[rng() % cand.size()]);
        }
      }
      int sg = I.surg[q];
      while (ok && st.surgLoad[sg * I.D + a] + I.dur[q] > I.surgMax[sg][a]) {
        cand.clear();
        for (int p = I.O; p < I.NP; p++) if (st.adm[p] == a && I.surg[p] == sg) cand.push_back(p);
        if (cand.empty()) { ok = false; break; }
        eject(cand[rng() % cand.size()]);
      }
      while (ok && st.otLoad[t * I.D + a] + I.dur[q] > I.otAvail[t][a]) {
        cand.clear();
        for (int p = I.O; p < I.NP; p++) if (st.adm[p] == a && st.ot[p] == t) cand.push_back(p);
        if (cand.empty()) { ok = false; break; }
        eject(cand[rng() % cand.size()]);
      }
      if (ok && (int)ej.size() > 3) ok = false;
      if (ok && !st.canAdd(q, a, r, t)) ok = false;
      if (!ok) { for (int i = (int)ej.size() - 1; i >= 0; i--) st.apply(ej[i][0], ej[i][1], ej[i][2], ej[i][3], +1); continue; }
      st.apply(q, a, r, t, +1);
      re.clear();
      for (auto& x : ej) {
        int p = x[0];
        long long bc = LLONG_MAX; int ba = -1, br = -1, bt = -1;
        for (int tr = 0; tr < 40; tr++) {
          int aa = I.rel[p] + rng() % (I.due[p] - I.rel[p] + 1), rr = rng() % I.R, tt = rng() % I.T;
          if (!st.canAdd(p, aa, rr, tt)) continue;
          long long c0 = st.cost(); st.apply(p, aa, rr, tt, +1); long long c = st.cost() - c0; st.apply(p, aa, rr, tt, -1);
          if (c < bc) { bc = c; ba = aa; br = rr; bt = tt; }
        }
        if (ba >= 0) { st.apply(p, ba, br, bt, +1); re.push_back({p, ba, br, bt}); }
      }
      long long d = st.cost() - cur;
      if (accept(d)) cur += d;
      else {
        for (int i = (int)re.size() - 1; i >= 0; i--) st.apply(re[i][0], re[i][1], re[i][2], re[i][3], -1);
        st.apply(q, a, r, t, -1);
        for (int i = (int)ej.size() - 1; i >= 0; i--) st.apply(ej[i][0], ej[i][1], ej[i][2], ej[i][3], +1);
      }
    } else if (mv < 45) {
      int p = I.O + rng() % I.P;
      int oa = st.adm[p], orr = st.room[p], ot = st.ot[p];
      if (oa >= 0) {
        if (!I.mand[p] && rng() % 10 == 0) {
          st.apply(p, oa, orr, ot, -1);
          long long d = st.cost() - cur;
          if (accept(d)) cur += d; else st.apply(p, oa, orr, ot, +1);
          continue;
        }
        int a = oa, r = orr, t = ot;
        int k = rng() % 4;
        if (k == 0 && rng() % 2) { a = oa + (rng() % 2 ? 1 : -1) * (1 + rng() % 2); if (a < I.rel[p] || a > I.due[p]) continue; }
        else if (k == 0 || k == 3) a = I.rel[p] + rng() % (I.due[p] - I.rel[p] + 1);
        if (k == 1 || k == 3) r = rng() % I.R;
        if (k == 2 || k == 3 || a != oa) {
          // prefer OT already used by surgeon that day
          if (rng() % 2) t = rng() % I.T;
          else {
            int s = I.surg[p]; int sd = s * I.D + a; t = rng() % I.T;
            for (int x = 0; x < I.T; x++) { int tt = (t + x) % I.T; if (st.sot[sd * I.T + tt] > 0 && !(tt == ot && a == oa)) { t = tt; break; } }
          }
        }
        if (a == oa && r == orr && t == ot) continue;
        st.apply(p, oa, orr, ot, -1);
        if (!st.canAdd(p, a, r, t)) { st.apply(p, oa, orr, ot, +1); continue; }
        st.apply(p, a, r, t, +1);
        long long d = st.cost() - cur;
        if (accept(d)) cur += d; else { st.apply(p, a, r, t, -1); st.apply(p, oa, orr, ot, +1); }
      } else {
        int a = I.rel[p] + rng() % (I.due[p] - I.rel[p] + 1);
        int r = rng() % I.R, t = rng() % I.T;
        if (!st.canAdd(p, a, r, t)) continue;
        st.apply(p, a, r, t, +1);
        long long d = st.cost() - cur;
        if (accept(d)) cur += d; else st.apply(p, a, r, t, -1);
      }
    } else if (mv < 55) {
      // swap two scheduled patients' rooms (and keep days)
      int p = I.O + rng() % I.P, q = I.O + rng() % I.P;
      if (p == q || st.adm[p] < 0 || st.adm[q] < 0 || st.room[p] == st.room[q]) continue;
      int ap = st.adm[p], rp = st.room[p], tp = st.ot[p], aq = st.adm[q], rq = st.room[q], tq = st.ot[q];
      st.apply(p, ap, rp, tp, -1); st.apply(q, aq, rq, tq, -1);
      bool ok = st.canAdd(p, ap, rq, tp);
      if (ok) { st.apply(p, ap, rq, tp, +1); ok = st.canAdd(q, aq, rp, tq); if (!ok) st.apply(p, ap, rq, tp, -1); }
      if (!ok) { st.apply(p, ap, rp, tp, +1); st.apply(q, aq, rq, tq, +1); continue; }
      st.apply(q, aq, rp, tq, +1);
      long long d = st.cost() - cur;
      if (accept(d)) cur += d;
      else { st.apply(q, aq, rp, tq, -1); st.apply(p, ap, rq, tp, -1); st.apply(p, ap, rp, tp, +1); st.apply(q, aq, rq, tq, +1); }
    } else if (mv < 62) {
      // exchange placement of scheduled p with q (q scheduled or unscheduled optional)
      int p = I.O + rng() % I.P, q = I.O + rng() % I.P;
      if (p == q || st.adm[p] < 0) continue;
      
      int ap = st.adm[p], rp = st.room[p], tp = st.ot[p], aq = st.adm[q], rq = st.room[q], tq = st.ot[q];
      if (ap < I.rel[q] || ap > I.due[q]) continue;
      if (aq >= 0 && (aq < I.rel[p] || aq > I.due[p])) continue;
      st.apply(p, ap, rp, tp, -1); if (aq >= 0) st.apply(q, aq, rq, tq, -1);
      bool ok = st.canAdd(q, ap, rp, tp);
      if (ok) { st.apply(q, ap, rp, tp, +1); if (aq >= 0) { ok = st.canAdd(p, aq, rq, tq); if (!ok) st.apply(q, ap, rp, tp, -1); } }
      if (!ok) { st.apply(p, ap, rp, tp, +1); if (aq >= 0) st.apply(q, aq, rq, tq, +1); continue; }
      if (aq >= 0) st.apply(p, aq, rq, tq, +1);
      long long d = st.cost() - cur;
      if (accept(d)) cur += d;
      else { if (aq >= 0) st.apply(p, aq, rq, tq, -1); st.apply(q, ap, rp, tp, -1); st.apply(p, ap, rp, tp, +1); if (aq >= 0) st.apply(q, aq, rq, tq, +1); }
    } else if (mv < 74) {
      // block nurse move: same room, same shift type, consecutive days
      int r = rng() % I.R, g = rng() % I.G;
      if (st.rdCnt[r * I.D + g / I.S] == 0) continue;
      auto& w = I.workingAt[g]; if (w.size() < 2) continue;
      int n2 = w[rng() % w.size()];
      chg.clear();
      int len = 1 + rng() % 6;
      for (int gg = g; gg < I.G && (int)chg.size() < len; gg += I.S) {
        if (I.nurseMax[n2][gg] < 0) break;
        if (st.rdCnt[r * I.D + gg / I.S] == 0) break;
        chg.push_back({gg, st.nurseOf[r * I.G + gg]});
      }
      for (int gg = g - I.S; gg >= 0 && (int)chg.size() < len; gg -= I.S) {
        if (I.nurseMax[n2][gg] < 0) break;
        if (st.rdCnt[r * I.D + gg / I.S] == 0) break;
        chg.push_back({gg, st.nurseOf[r * I.G + gg]});
      }
      for (auto& [gg, o] : chg) st.setNurse(r, gg, n2);
      long long d = st.cost() - cur;
      if (accept(d)) cur += d; else for (auto& [gg, o] : chg) st.setNurse(r, gg, o);
    } else if (mv < 87) {
      int r = rng() % I.R, g = rng() % I.G;
      if (st.rdCnt[r * I.D + g / I.S] == 0) continue;
      auto& w = I.workingAt[g]; if (w.size() < 2) continue;
      int n1 = st.nurseOf[r * I.G + g], n2 = w[rng() % w.size()];
      if (rng() % 2) {
        int gg = g + (rng() % 2 ? I.S : -I.S);
        if (rng() % 2) { int r2 = rng() % I.R; if (st.nurseOf[r2 * I.G + g] >= 0) n2 = st.nurseOf[r2 * I.G + g]; }
        else if (gg >= 0 && gg < I.G && st.nurseOf[r * I.G + gg] >= 0 && I.nurseMax[st.nurseOf[r * I.G + gg]][g] >= 0) n2 = st.nurseOf[r * I.G + gg];
      }
      if (n1 == n2) continue;
      st.setNurse(r, g, n2);
      long long d = st.cost() - cur;
      if (accept(d)) cur += d; else st.setNurse(r, g, n1);
    } else {
      // swap nurses of two rooms in same shift, or extend nurse to next shift block
      int r1 = rng() % I.R, r2 = rng() % I.R, g = rng() % I.G;
      if (r1 == r2) continue;
      if (rng() % 2) {
        int len = 2 + rng() % 5;
        chg.clear();
        for (int gg = g; gg < I.G && (int)chg.size() < len; gg += I.S) {
          int a1 = st.nurseOf[r1 * I.G + gg], a2 = st.nurseOf[r2 * I.G + gg];
          chg.push_back({gg, 0});
          st.setNurse(r1, gg, a2); st.setNurse(r2, gg, a1);
        }
        long long d = st.cost() - cur;
        if (accept(d)) cur += d;
        else for (auto& [gg, o] : chg) { int a1 = st.nurseOf[r1 * I.G + gg], a2 = st.nurseOf[r2 * I.G + gg]; st.setNurse(r1, gg, a2); st.setNurse(r2, gg, a1); }
        if (cur < localBest) { localBest = cur; if (cur < bestCost) offer(st); }
        continue;
      }
      int n1 = st.nurseOf[r1 * I.G + g], n2 = st.nurseOf[r2 * I.G + g];
      if (n1 == n2) continue;
      if (st.rdCnt[r1 * I.D + g / I.S] == 0 && st.rdCnt[r2 * I.D + g / I.S] == 0) continue;
      st.setNurse(r1, g, n2); st.setNurse(r2, g, n1);
      long long d = st.cost() - cur;
      if (accept(d)) cur += d; else { st.setNurse(r2, g, n2); st.setNurse(r1, g, n1); }
    }
    if (cur < localBest) {
      localBest = cur;
      if (cur < bestCost) offer(st);
    }
  }
  fprintf(stderr, "thread %d iters %lld best %lld\n", tid, it, localBest);
}

int main(int argc, char** argv) {
  T0 = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  double tl = atof(argv[3]); unsigned seed = atoi(argv[4]);
  load(argv[1]);
  timeLimit = max(0.5, tl - max(2.0, 0.01 * tl));
  int nt = 4;
  vector<thread> th;
  for (int i = 0; i < nt; i++) th.emplace_back(worker, i, seed);
  for (auto& t : th) t.join();
  if (!haveBest) { fprintf(stderr, "no feasible solution found\n"); return 1; }
  fprintf(stderr, "best %lld comps:", bestCost);
  for (int i = 0; i < 9; i++) fprintf(stderr, " %lld", bestState.comp[i]);
  fprintf(stderr, "\n");
  writeSol(bestState, argv[2]);
  return 0;
}
