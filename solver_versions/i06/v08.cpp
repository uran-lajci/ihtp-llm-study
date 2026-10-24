// IHTP solver: simulated annealing with penalized hard constraints, 4 threads.
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

struct Inst {
  int D, NS, P, O, N, R, T, S, AG;
  ll wAge, wSkill, wCont, wExc, wOpen, wTrans, wDelay, wUns;
  vector<string> shiftNames, pid, rid, tid, nid;
  // unified patients (0..P-1) + occupants (P..P+O-1)
  vector<int> mand, gender, age, los, rel, last, dur, surg, occRoom;
  vector<vector<int>> wl, sk;
  vector<vector<char>> incompat; // [p][r]
  vector<vector<int>> compatRooms;
  vector<int> cap;
  vector<vector<int>> otAvail, surgMax;
  vector<int> nskill;
  vector<vector<int>> surgPats;
  vector<vector<int>> maxLoad; // [n][s], -1 not working
  vector<vector<int>> working; // [s] -> nurses
} I;

void readInstance(const string &fn) {
  ifstream f(fn); json j; f >> j;
  I.D = j["days"]; I.NS = I.D * 3;
  for (auto &s : j["shift_types"]) I.shiftNames.push_back(s);
  vector<string> ags; for (auto &a : j["age_groups"]) ags.push_back(a);
  I.AG = ags.size();
  auto agi = [&](const string &s){ for (int i=0;i<(int)ags.size();i++) if (ags[i]==s) return i; return 0; };
  auto &w = j["weights"];
  I.wAge = w["room_mixed_age"]; I.wSkill = w["room_nurse_skill"]; I.wCont = w["continuity_of_care"];
  I.wExc = w["nurse_eccessive_workload"]; I.wOpen = w["open_operating_theater"]; I.wTrans = w["surgeon_transfer"];
  I.wDelay = w["patient_delay"]; I.wUns = w["unscheduled_optional"];
  map<string,int> rmap, tmap, smap;
  for (auto &r : j["rooms"]) { rmap[r["id"]] = I.R++; I.rid.push_back(r["id"]); I.cap.push_back(r["capacity"]); }
  I.T = 0; for (auto &t : j["operating_theaters"]) { tmap[t["id"]] = I.T++; I.tid.push_back(t["id"]); I.otAvail.push_back(t["availability"].get<vector<int>>()); }
  I.S = 0; for (auto &s : j["surgeons"]) { smap[s["id"]] = I.S++; I.surgMax.push_back(s["max_surgery_time"].get<vector<int>>()); }
  I.P = j["patients"].size(); I.O = j["occupants"].size();
  int PO = I.P + I.O;
  I.mand.assign(PO,0); I.gender.assign(PO,0); I.age.assign(PO,0); I.los.assign(PO,0); I.rel.assign(PO,0); I.last.assign(PO,0);
  I.dur.assign(PO,0); I.surg.assign(PO,0); I.occRoom.assign(PO,-1); I.wl.resize(PO); I.sk.resize(PO);
  I.incompat.assign(PO, vector<char>(I.R,0)); I.compatRooms.resize(PO);
  int i = 0;
  for (auto &p : j["patients"]) {
    I.pid.push_back(p["id"]);
    I.mand[i] = p["mandatory"].get<bool>();
    I.gender[i] = (p["gender"] == "A") ? 0 : 1;
    I.age[i] = agi(p["age_group"]);
    I.los[i] = p["length_of_stay"];
    I.rel[i] = p["surgery_release_day"];
    I.last[i] = I.mand[i] ? (int)p["surgery_due_day"] : I.D - 1;
    I.dur[i] = p["surgery_duration"];
    I.surg[i] = smap[p["surgeon_id"]];
    for (auto &r : p["incompatible_room_ids"]) I.incompat[i][rmap[r]] = 1;
    I.wl[i] = p["workload_produced"].get<vector<int>>();
    I.sk[i] = p["skill_level_required"].get<vector<int>>();
    for (int r = 0; r < I.R; r++) if (!I.incompat[i][r]) I.compatRooms[i].push_back(r);
    i++;
  }
  for (auto &p : j["occupants"]) {
    I.pid.push_back(p["id"]);
    I.gender[i] = (p["gender"] == "A") ? 0 : 1;
    I.age[i] = agi(p["age_group"]);
    I.los[i] = p["length_of_stay"];
    I.wl[i] = p["workload_produced"].get<vector<int>>();
    I.sk[i] = p["skill_level_required"].get<vector<int>>();
    I.occRoom[i] = rmap[p["room_id"]];
    i++;
  }
  I.surgPats.assign(I.S, {});
  for (int q = 0; q < I.P; q++) I.surgPats[I.surg[q]].push_back(q);
  I.N = j["nurses"].size();
  I.nskill.assign(I.N,0); I.maxLoad.assign(I.N, vector<int>(I.NS,-1)); I.working.assign(I.NS, {});
  int n = 0;
  for (auto &nu : j["nurses"]) {
    I.nid.push_back(nu["id"]); I.nskill[n] = nu["skill_level"];
    for (auto &ws : nu["working_shifts"]) {
      int d = ws["day"]; string sh = ws["shift"]; int k = 0;
      for (int q = 0; q < 3; q++) if (I.shiftNames[q] == sh) k = q;
      int s = d*3+k; if (s < I.NS) { I.maxLoad[n][s] = ws["max_load"]; I.working[s].push_back(n); }
    }
    n++;
  }
}

ll HW = 2000; // hard weight (room, mandatory)
ll HM = 2000; // hard weight per minute overtime

struct Sol {
  vector<int> adm, room, ot;
  vector<int> nurseOf; // [r*NS+s]
};

struct State {
  int PO;
  vector<int> adm, room, ot;
  vector<vector<int>> rdList; // r*D+d
  vector<int> rdCnt, rdA, rdB; vector<int> rdAge; // (r*D+d)*AG+ag
  vector<int> nurseOf; // r*NS+s
  vector<int> load; // n*NS+s
  vector<int> cnt; // i*N+n
  vector<int> distinct;
  vector<int> otLoad, otCnt; // t*D+d
  vector<int> surgLoad; // s*D+d
  vector<int> surgOT; // (s*D+d)*T+t
  vector<int> surgNum; // s*D+d
  ll cost = 0; ll hard = 0;
  mt19937_64 rng;

  inline ll rdCost(int k) const {
    ll c = 0; int cp = I.cap[k / I.D];
    if (rdCnt[k] > cp) c += HW * (rdCnt[k] - cp);
    c += HW * min(rdA[k], rdB[k]);
    if (rdCnt[k] > 1) {
      int mn = -1, mx = -1; const int *a = &rdAge[k*I.AG];
      for (int g = 0; g < I.AG; g++) if (a[g]) { if (mn < 0) mn = g; mx = g; }
      c += I.wAge * (mx - mn);
    }
    return c;
  }
  inline ll rdHard(int k) const { int cp = I.cap[k / I.D]; return max(0, rdCnt[k]-cp) + min(rdA[k], rdB[k]); }
  inline ll excess(int n, int s, int l) const { return max(0, l - I.maxLoad[n][s]); }

  // place (sign=+1) or remove (sign=-1) patient i using adm/room/ot; returns delta cost
  ll place(int i, int sign) {
    ll delta = 0, dh = 0;
    int d0 = adm[i], r = room[i];
    int dEnd = min(I.D, d0 + I.los[i]);
    int distBefore = distinct[i];
    for (int d = d0; d < dEnd; d++) {
      int k = r * I.D + d;
      ll b = rdCost(k), bh = rdHard(k);
      rdCnt[k] += sign; if (I.gender[i]==0) rdA[k] += sign; else rdB[k] += sign;
      rdAge[k*I.AG + I.age[i]] += sign;
      if (sign > 0) rdList[k].push_back(i);
      else { auto &L = rdList[k]; for (size_t q = 0; q < L.size(); q++) if (L[q]==i) { L[q] = L.back(); L.pop_back(); break; } }
      delta += rdCost(k) - b; dh += rdHard(k) - bh;
      for (int s = d*3; s < d*3+3; s++) {
        int n = nurseOf[r*I.NS+s]; int idx = s - d0*3;
        int w = I.wl[i][idx];
        int &L = load[n*I.NS+s];
        ll eb = excess(n,s,L); L += sign*w; delta += I.wExc * (excess(n,s,L) - eb);
        int sd = I.sk[i][idx] - I.nskill[n]; if (sd > 0) delta += sign * I.wSkill * sd;
        int &c = cnt[i*I.N+n];
        if (sign > 0) { if (c++ == 0) distinct[i]++; } else { if (--c == 0) distinct[i]--; }
      }
    }
    delta += I.wCont * (distinct[i] - distBefore);
    if (i < I.P) {
      int t = ot[i], su = I.surg[i];
      int kt = t*I.D+d0;
      ll ob = max(0, otLoad[kt] - I.otAvail[t][d0]);
      otLoad[kt] += sign*I.dur[i];
      ll oa = max(0, otLoad[kt] - I.otAvail[t][d0]);
      dh += oa - ob; delta += HM*(oa-ob);
      int cb = otCnt[kt]; otCnt[kt] += sign;
      if (cb == 0 && otCnt[kt] > 0) delta += I.wOpen; else if (cb > 0 && otCnt[kt] == 0) delta -= I.wOpen;
      int ks = su*I.D+d0;
      ll sb = max(0, surgLoad[ks] - I.surgMax[su][d0]);
      surgLoad[ks] += sign*I.dur[i];
      ll sa = max(0, surgLoad[ks] - I.surgMax[su][d0]);
      dh += sa - sb; delta += HM*(sa-sb);
      int &so = surgOT[ks*I.T+t]; int nb = surgNum[ks];
      int sob = so; so += sign;
      if (sob == 0 && so > 0) surgNum[ks]++; else if (sob > 0 && so == 0) surgNum[ks]--;
      delta += I.wTrans * (max(0, surgNum[ks]-1) - max(0, nb-1));
      delta += sign * I.wDelay * (d0 - I.rel[i]);
      if (I.mand[i]) { delta -= sign * HW; dh -= sign; } else delta -= sign * I.wUns;
    }
    cost += delta; hard += dh;
    return delta;
  }
  ll removeP(int i) { ll d = place(i, -1); adm[i] = -1; return d; }
  ll addP(int i, int d, int r, int t) { adm[i] = d; room[i] = r; ot[i] = t; return place(i, +1); }

  ll setNurse(int r, int s, int n2) {
    int n1 = nurseOf[r*I.NS+s]; if (n1 == n2) return 0;
    int d = s / 3; ll delta = 0; int L = 0;
    for (int i : rdList[r*I.D+d]) {
      int idx = s - adm[i]*3;
      L += I.wl[i][idx];
      int req = I.sk[i][idx];
      delta += I.wSkill * (max(0, req - I.nskill[n2]) - max(0, req - I.nskill[n1]));
      int &c1 = cnt[i*I.N+n1]; if (--c1 == 0) { distinct[i]--; delta -= I.wCont; }
      int &c2 = cnt[i*I.N+n2]; if (c2++ == 0) { distinct[i]++; delta += I.wCont; }
    }
    int &l1 = load[n1*I.NS+s], &l2 = load[n2*I.NS+s];
    ll e = excess(n1,s,l1) + excess(n2,s,l2);
    l1 -= L; l2 += L;
    delta += I.wExc * (excess(n1,s,l1) + excess(n2,s,l2) - e);
    nurseOf[r*I.NS+s] = n2;
    cost += delta; return delta;
  }

  void loadSol(const Sol &so) {
    PO = I.P + I.O;
    adm.assign(PO,-1); room.assign(PO,-1); ot.assign(PO,-1);
    rdList.assign(I.R*I.D, {}); rdCnt.assign(I.R*I.D,0); rdA = rdCnt; rdB = rdCnt; rdAge.assign(I.R*I.D*I.AG,0);
    nurseOf = so.nurseOf;
    load.assign(I.N*I.NS,0); cnt.assign(PO*I.N,0); distinct.assign(PO,0);
    otLoad.assign(I.T*I.D,0); otCnt = otLoad; surgLoad.assign(I.S*I.D,0); surgOT.assign(I.S*I.D*I.T,0); surgNum.assign(I.S*I.D,0);
    cost = 0; hard = 0;
    for (int i = 0; i < I.P; i++) { if (I.mand[i]) { cost += HW; hard++; } else cost += I.wUns; }
    for (int i = 0; i < PO; i++) if (so.adm[i] >= 0) addP(i, so.adm[i], so.room[i], so.ot[i]);
  }
  void init(uint64_t seed) {
    rng.seed(seed);
    PO = I.P + I.O;
    adm.assign(PO,-1); room.assign(PO,-1); ot.assign(PO,-1);
    rdList.assign(I.R*I.D, {}); rdCnt.assign(I.R*I.D,0); rdA = rdCnt; rdB = rdCnt; rdAge.assign(I.R*I.D*I.AG,0);
    nurseOf.assign(I.R*I.NS, 0);
    load.assign(I.N*I.NS,0); cnt.assign(PO*I.N,0); distinct.assign(PO,0);
    otLoad.assign(I.T*I.D,0); otCnt = otLoad; surgLoad.assign(I.S*I.D,0); surgOT.assign(I.S*I.D*I.T,0); surgNum.assign(I.S*I.D,0);
    cost = 0; hard = 0;
    for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) {
      auto &W = I.working[s]; nurseOf[r*I.NS+s] = W.empty() ? 0 : W[rng() % W.size()];
    }
    // unscheduled cost baseline
    for (int i = 0; i < I.P; i++) { if (I.mand[i]) { cost += HW; hard++; } else cost += I.wUns; }
    for (int i = I.P; i < PO; i++) { adm[i] = 0; room[i] = I.occRoom[i]; place(i, +1); }
    // greedy insertion: mandatory first, by due day
    vector<int> order(I.P); iota(order.begin(), order.end(), 0);
    shuffle(order.begin(), order.end(), rng);
    stable_sort(order.begin(), order.end(), [&](int a, int b){ if (I.mand[a]!=I.mand[b]) return I.mand[a] > I.mand[b]; return I.last[a] < I.last[b]; });
    for (int i : order) {
      ll best = LLONG_MAX; int bd=-1, br=-1, bt=-1;
      // proper evaluation loop
      for (int d = I.rel[i]; d <= I.last[i]; d++) for (int r : I.compatRooms[i]) for (int t = 0; t < I.T; t++) {
        ll dl = addP(i,d,r,t); removeP(i);
        if (dl < best) { best = dl; bd=d; br=r; bt=t; }
      }
      if (bd >= 0 && (I.mand[i] || best < 0)) addP(i,bd,br,bt);
    }
  }

  ll fullCost(ll &h) {
    // recompute from scratch for verification
    State tmp; tmp.rng.seed(1);
    tmp.PO = PO;
    tmp.adm.assign(PO,-1); tmp.room.assign(PO,-1); tmp.ot.assign(PO,-1);
    tmp.rdList.assign(I.R*I.D, {}); tmp.rdCnt.assign(I.R*I.D,0); tmp.rdA = tmp.rdCnt; tmp.rdB = tmp.rdCnt; tmp.rdAge.assign(I.R*I.D*I.AG,0);
    tmp.nurseOf = nurseOf;
    tmp.load.assign(I.N*I.NS,0); tmp.cnt.assign(PO*I.N,0); tmp.distinct.assign(PO,0);
    tmp.otLoad.assign(I.T*I.D,0); tmp.otCnt = tmp.otLoad; tmp.surgLoad.assign(I.S*I.D,0); tmp.surgOT.assign(I.S*I.D*I.T,0); tmp.surgNum.assign(I.S*I.D,0);
    tmp.cost = 0; tmp.hard = 0;
    for (int i = 0; i < I.P; i++) { if (I.mand[i]) { tmp.cost += HW; tmp.hard++; } else tmp.cost += I.wUns; }
    for (int i = 0; i < PO; i++) if (adm[i] >= 0) tmp.addP(i, adm[i], room[i], ot[i]);
    h = tmp.hard; return tmp.cost;
  }

  Sol snapshot() const { return Sol{adm, room, ot, nurseOf}; }
};

atomic<bool> stopFlag{false};
chrono::steady_clock::time_point T0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

struct Result { ll cost = LLONG_MAX; ll hard = LLONG_MAX; Sol sol; };
mutex gmu; ll gBest = LLONG_MAX; Sol gSol;

void runSA(uint64_t seed, double endTime, Result &res, int tid) {
  State st; st.init(seed);
  ll bestCost = LLONG_MAX;
  res.hard = st.hard; res.cost = st.cost; res.sol = st.snapshot();
  if (st.hard == 0) bestCost = st.cost;
  auto &rng = st.rng;
  uniform_real_distribution<double> U(0,1);
  double startT = elapsed();
  double Tmax = getenv("TMAX") ? atof(getenv("TMAX")) : 30.0, Tmin = getenv("TMIN") ? atof(getenv("TMIN")) : 0.2;
  double T = Tmax;
  vector<int> sched; 
  long long it = 0;
  int P = I.P;
  // restart-based cooling: cycles
  double PPAT = getenv("PPAT") ? atof(getenv("PPAT")) : 0.45;
  bool SHARE = getenv("SHARE") ? atoi(getenv("SHARE")) : 1;
  double ncyc = getenv("NCYC") ? atof(getenv("NCYC")) : max(4.0, min(12.0, (endTime - startT) / 10.0));
  double cycleLen = max(2.0, (endTime - startT) / ncyc);
  double cycleStart = startT;
  while (true) {
    if ((it & 255) == 0) {
      double now = elapsed();
      if (now >= endTime) break;
      double frac = (now - cycleStart) / cycleLen;
      if (frac >= 1.0) {
        cycleStart = now; frac = 0; if (endTime - now < cycleLen*1.2) cycleLen = endTime - now;
        if (bestCost < LLONG_MAX) {
          lock_guard<mutex> lk(gmu);
          if (bestCost < gBest) { gBest = bestCost; gSol = res.sol; }
        }
        if (SHARE) {
          Sol cp; bool ok = false;
          { lock_guard<mutex> lk(gmu); if (gBest < LLONG_MAX && (st.hard > 0 || gBest < st.cost)) { cp = gSol; ok = true; } }
          if (ok) st.loadSol(cp);
        }
      }
      T = Tmax * pow(Tmin / Tmax, frac);
    }
    it++;
    double mv = U(rng);
    ll delta = 0;
    if (mv < PPAT && P > 0) {
      int i = rng() % P;
      if (st.hard > 0 && U(rng) < 0.5) {
        for (int tries = 0; tries < 20; tries++) {
          int q = rng() % P; if (st.adm[q] < 0) { if (I.mand[q]) { i = q; break; } continue; }
          int ks = I.surg[q]*I.D + st.adm[q];
          if (st.surgLoad[ks] > I.surgMax[I.surg[q]][st.adm[q]] || st.otLoad[st.ot[q]*I.D+st.adm[q]] > I.otAvail[st.ot[q]][st.adm[q]]) { i = q; break; }
          bool bad = false;
          for (int d = st.adm[q]; d < min(I.D, st.adm[q]+I.los[q]); d++) if (st.rdHard(st.room[q]*I.D+d)) { bad = true; break; }
          if (bad) { i = q; break; }
        }
      }
      if (I.compatRooms[i].empty()) continue;
      int od = st.adm[i], orr = st.room[i], oot = st.ot[i];
      double m2 = U(rng);
      if (od >= 0 && U(rng) < (st.hard > 0 ? 0.3 : 0.08)) {
        // ejection chain on surgeon days
        struct Rec { int p, d, r, t; }; Rec recs[6]; int nr = 0;
        int cur = i; delta = 0; int su = I.surg[i];
        for (int depth = 0; depth < 5; depth++) {
          int cd = st.adm[cur];
          int span = I.last[cur] - I.rel[cur] + 1;
          recs[nr++] = {cur, cd, st.room[cur], st.ot[cur]};
          int t = st.ot[cur];
          delta += st.removeP(cur);
          if (span <= 1 || (!I.mand[cur] && U(rng) < 0.3)) { if (!I.mand[cur]) break; }
          int d = I.rel[cur] + rng() % span; if (d == cd) d = I.rel[cur] + (d - I.rel[cur] + 1) % span;
          if (U(rng) < 0.5) t = rng() % I.T;
          ll bd = LLONG_MAX; int brr = -1;
          for (int rr : I.compatRooms[cur]) { ll x = st.addP(cur, d, rr, t); st.removeP(cur); if (x < bd) { bd = x; brr = rr; } }
          delta += st.addP(cur, d, brr, t);
          if (st.surgLoad[su*I.D+d] <= I.surgMax[su][d]) break;
          // pick another patient of same surgeon on day d
          int cand[64]; int nc = 0;
          for (int q : I.surgPats[su]) if (st.adm[q] == d && q != cur && nc < 64 && !I.compatRooms[q].empty()) {
            bool used = false; for (int z = 0; z < nr; z++) if (recs[z].p == q) used = true;
            if (!used) cand[nc++] = q; }
          if (nc == 0) break;
          cur = cand[rng() % nc];
        }
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else {
          for (int z = nr-1; z >= 0; z--) { auto &R = recs[z]; if (st.adm[R.p] >= 0) st.removeP(R.p); st.addP(R.p, R.d, R.r, R.t); }
        }
        goto done;
      }
      if (od < 0) {
        // schedule
        int d = I.rel[i] + rng() % (I.last[i] - I.rel[i] + 1);
        auto &CR = I.compatRooms[i]; if (CR.empty()) continue;
        int r = CR[rng() % CR.size()]; int t = rng() % I.T;
        if (U(rng) < 0.5) { ll bd = LLONG_MAX; for (int rr : CR) { ll x = st.addP(i, d, rr, t); st.removeP(i); if (x < bd) { bd = x; r = rr; } } }
        delta = st.addP(i, d, r, t);
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else st.removeP(i);
      } else if (m2 < 0.08 && !I.mand[i]) {
        delta = st.removeP(i);
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else st.addP(i, od, orr, oot);
      } else if (m2 < 0.35) {
        // swap with another scheduled patient (room / day+ot)
        int j = rng() % P;
        if (U(rng) < 0.5) { auto &SP = I.surgPats[I.surg[i]]; j = SP[rng() % SP.size()]; }
        if (j == i || I.compatRooms[j].empty()) continue;
        if (st.adm[j] < 0) {
          if (I.mand[i] || od < I.rel[j] || od > I.last[j]) continue;
          int r = orr; 
          delta = st.removeP(i);
          if (I.incompat[j][r] || U(rng) < 0.5) { ll bd = LLONG_MAX; for (int rr : I.compatRooms[j]) { ll x = st.addP(j, od, rr, oot); st.removeP(j); if (x < bd) { bd = x; r = rr; } } }
          delta += st.addP(j, od, r, oot);
          if (delta <= 0 || U(rng) < exp(-delta / T)) {} else { st.removeP(j); st.addP(i, od, orr, oot); }
          goto done;
        }
        int jd = st.adm[j], jr = st.room[j], jt = st.ot[j];
        if (U(rng) < 0.5) {
          if (I.incompat[i][jr] || I.incompat[j][orr] || jr == orr) continue;
          delta = st.removeP(i); delta += st.removeP(j);
          delta += st.addP(i, od, jr, oot); delta += st.addP(j, jd, orr, jt);
        } else {
          if (jd < I.rel[i] || jd > I.last[i] || od < I.rel[j] || od > I.last[j]) continue;
          if (I.incompat[i][jr] || I.incompat[j][orr]) continue;
          delta = st.removeP(i); delta += st.removeP(j);
          delta += st.addP(i, jd, jr, jt); delta += st.addP(j, od, orr, oot);
        }
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else {
          st.removeP(i); st.removeP(j); st.addP(i, od, orr, oot); st.addP(j, jd, jr, jt);
        }
      } else {
        int d = od, r = orr, t = oot;
        double m3 = U(rng);
        if (m3 < 0.4) { auto &CR = I.compatRooms[i]; r = CR[rng() % CR.size()]; }
        else if (m3 < 0.55) { t = rng() % I.T; }
        else {
          int span = I.last[i] - I.rel[i] + 1;
          if (U(rng) < 0.5) { d = od + (U(rng) < 0.5 ? -1 : 1); if (d < I.rel[i] || d > I.last[i]) continue; }
          else d = I.rel[i] + rng() % span;
          if (U(rng) < 0.3) t = rng() % I.T;
          if (U(rng) < 0.3) { auto &CR = I.compatRooms[i]; r = CR[rng() % CR.size()]; }
        }
        if (U(rng) < 0.3) {
          // pick best room for chosen day/ot
          if (d == od && t == oot && U(rng) < 0.5) t = rng() % I.T;
          delta = st.removeP(i);
          ll bd = LLONG_MAX; int brr = -1;
          for (int rr : I.compatRooms[i]) { ll x = st.addP(i, d, rr, t); st.removeP(i); if (x < bd) { bd = x; brr = rr; } }
          r = brr; delta += st.addP(i, d, r, t);
          if (delta <= 0 || U(rng) < exp(-delta / T)) {} else { st.removeP(i); st.addP(i, od, orr, oot); }
          goto done;
        }
        if (d == od && r == orr && t == oot) continue;
        delta = st.removeP(i); delta += st.addP(i, d, r, t);
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else { st.removeP(i); st.addP(i, od, orr, oot); }
      }
    } else {
      int r = rng() % I.R, s = rng() % I.NS;
      auto &W = I.working[s]; if (W.size() < 2) continue;
      int n1 = st.nurseOf[r*I.NS+s];
      double m2 = U(rng);
      if (m2 < 0.15) {
        // block move: assign nurse n2 to room r on consecutive same-type shifts
        int n2 = W[rng() % W.size()]; if (n2 == n1) continue;
        int len = 2 + rng() % 6;
        int chg[16][2]; int nc = 0; delta = 0;
        int st0 = s; while (st0 - 3 >= 0 && I.maxLoad[n2][st0-3] >= 0 && (s - st0)/3 < len/2) st0 -= 3;
        for (int q = st0; q < I.NS && nc < len && I.maxLoad[n2][q] >= 0; q += 3) {
          chg[nc][0] = q; chg[nc][1] = st.nurseOf[r*I.NS+q]; nc++;
          delta += st.setNurse(r, q, n2);
        }
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else { for (int z = nc-1; z >= 0; z--) st.setNurse(r, chg[z][0], chg[z][1]); }
      } else if (m2 < 0.4) {
        int r2 = rng() % I.R; if (r2 == r) continue;
        int n2 = st.nurseOf[r2*I.NS+s]; if (n2 == n1) continue;
        delta = st.setNurse(r, s, n2); delta += st.setNurse(r2, s, n1);
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else { st.setNurse(r2, s, n2); st.setNurse(r, s, n1); }
      } else {
        int n2;
        if (m2 < 0.6) {
          // copy a neighbour nurse
          int cand[4] = {s-3, s+3, s-1, s+1}; int s2 = cand[rng()%4];
          if (s2 < 0 || s2 >= I.NS) continue;
          n2 = st.nurseOf[r*I.NS+s2]; if (I.maxLoad[n2][s] < 0) continue;
        } else n2 = W[rng() % W.size()];
        if (n2 == n1) continue;
        delta = st.setNurse(r, s, n2);
        if (delta <= 0 || U(rng) < exp(-delta / T)) {} else st.setNurse(r, s, n1);
      }
    }
    done:
    if (res.hard > 0 && (st.hard < res.hard || (st.hard == res.hard && st.cost < res.cost))) {
      res.hard = st.hard; res.cost = st.cost; res.sol = st.snapshot();
      if (st.hard == 0) bestCost = st.cost;
    } else if (st.hard == 0 && st.cost < bestCost) {
      bestCost = st.cost;
      res.cost = bestCost; res.sol = st.snapshot();
    }
  }
  ll h; ll fc = st.fullCost(h);
  { ll rc=0, ot=0, sg=0, mu=0;
    for (int k = 0; k < I.R*I.D; k++) rc += st.rdHard(k);
    for (int t = 0; t < I.T; t++) for (int d = 0; d < I.D; d++) ot += max(0, st.otLoad[t*I.D+d]-I.otAvail[t][d]);
    for (int s = 0; s < I.S; s++) for (int d = 0; d < I.D; d++) sg += max(0, st.surgLoad[s*I.D+d]-I.surgMax[s][d]);
    for (int i = 0; i < I.P; i++) if (I.mand[i] && st.adm[i] < 0) mu++;
    fprintf(stderr, "room %lld ot %lld surg %lld mand %lld\n", rc, ot, sg, mu); }
  fprintf(stderr, "[t%d] iters=%lld cur=%lld (full %lld h=%lld/%lld) best=%lld\n", tid, it, st.cost, fc, st.hard, h, bestCost);
}

void writeSol(const string &fn, const Sol &s) {
  json out; out["patients"] = json::array();
  for (int i = 0; i < I.P; i++) {
    json p; p["id"] = I.pid[i];
    if (s.adm[i] < 0) p["admission_day"] = "none";
    else { p["admission_day"] = s.adm[i]; p["room"] = I.rid[s.room[i]]; p["operating_theater"] = I.tid[s.ot[i]]; }
    out["patients"].push_back(p);
  }
  out["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json nu; nu["id"] = I.nid[n]; nu["assignments"] = json::array();
    for (int sft = 0; sft < I.NS; sft++) {
      if (I.maxLoad[n][sft] < 0) continue;
      json rooms = json::array();
      for (int r = 0; r < I.R; r++) if (s.nurseOf[r*I.NS+sft] == n) rooms.push_back(I.rid[r]);
      json a; a["day"] = sft/3; a["shift"] = I.shiftNames[sft%3]; a["rooms"] = rooms;
      nu["assignments"].push_back(a);
    }
    out["nurses"].push_back(nu);
  }
  ofstream f(fn); f << out.dump(1) << endl;
}

int main(int argc, char **argv) {
  T0 = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  double limit = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  readInstance(argv[1]);
  if (getenv("HW")) HW = atoll(getenv("HW"));
  if (getenv("HM")) HM = atoll(getenv("HM"));
  double endTime = limit - max(0.5, min(8.0, limit * 0.02));
  int NT = 4;
  vector<Result> res(NT);
  vector<thread> th;
  for (int t = 0; t < NT; t++) th.emplace_back(runSA, seed * 1000 + t * 7919 + 1, endTime, ref(res[t]), t);
  for (auto &t : th) t.join();
  int b = 0; for (int t = 1; t < NT; t++) if (res[t].hard < res[b].hard || (res[t].hard == res[b].hard && res[t].cost < res[b].cost)) b = t;
  if (res[b].hard > 0) fprintf(stderr, "no feasible solution found (hard=%lld)\n", res[b].hard);
  fprintf(stderr, "best cost %lld\n", res[b].cost);
  writeSol(argv[2], res[b].sol);
  return 0;
}
