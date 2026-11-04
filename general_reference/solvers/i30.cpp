#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static const ll HARD = 20000;

struct Inst {
  int D, S, R, T, U, N, P, O, PO, A, L;
  int wAge, wSkill, wCont, wExc, wOpen, wTrans, wDelay, wUnsch;
  vector<string> shiftNames, roomId, otId, nurseId, patId;
  vector<int> cap;
  vector<int> los, gender, age, rel, last, dur, surg, mand;
  vector<vector<int>> wl, sk;
  vector<vector<char>> roomOK; // patient x room
  vector<vector<int>> okRooms;
  vector<int> occRoom;
  vector<int> nsk;
  vector<int> maxLoad; // n*S+s, -1 not working
  vector<vector<int>> workers; // per s
  vector<int> otAvail; // t*D+d
  vector<int> surgMax; // u*D+d
};
Inst I;

void readInst(const string& fn) {
  ifstream f(fn); json j; f >> j;
  I.D = j["days"]; I.L = j["skill_levels"];
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  I.S = I.D * 3;
  vector<string> ages; for (auto& a : j["age_groups"]) ages.push_back(a);
  I.A = ages.size();
  auto& w = j["weights"];
  I.wAge = w["room_mixed_age"]; I.wSkill = w["room_nurse_skill"]; I.wCont = w["continuity_of_care"];
  I.wExc = w["nurse_eccessive_workload"]; I.wOpen = w["open_operating_theater"]; I.wTrans = w["surgeon_transfer"];
  I.wDelay = w["patient_delay"]; I.wUnsch = w["unscheduled_optional"];
  map<string,int> rm, om, um, am;
  for (int i = 0; i < I.A; i++) am[ages[i]] = i;
  I.R = j["rooms"].size();
  for (int r = 0; r < I.R; r++) { I.roomId.push_back(j["rooms"][r]["id"]); I.cap.push_back(j["rooms"][r]["capacity"]); rm[I.roomId[r]] = r; }
  I.T = j["operating_theaters"].size();
  for (int t = 0; t < I.T; t++) { I.otId.push_back(j["operating_theaters"][t]["id"]); om[I.otId[t]] = t;
    for (int d = 0; d < I.D; d++) I.otAvail.push_back(j["operating_theaters"][t]["availability"][d]); }
  I.U = j["surgeons"].size();
  for (int u = 0; u < I.U; u++) { um[j["surgeons"][u]["id"]] = u;
    for (int d = 0; d < I.D; d++) I.surgMax.push_back(j["surgeons"][u]["max_surgery_time"][d]); }
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.PO = I.P + I.O;
  I.los.resize(I.PO); I.gender.resize(I.PO); I.age.resize(I.PO); I.rel.assign(I.PO,0); I.last.assign(I.PO,0);
  I.dur.assign(I.PO,0); I.surg.assign(I.PO,0); I.mand.assign(I.PO,0); I.wl.resize(I.PO); I.sk.resize(I.PO);
  I.roomOK.assign(I.PO, vector<char>(I.R,1)); I.okRooms.resize(I.PO); I.occRoom.assign(I.PO,-1);
  for (int p = 0; p < I.PO; p++) {
    json& q = p < I.P ? j["patients"][p] : j["occupants"][p - I.P];
    I.patId.push_back(q["id"]);
    I.los[p] = q["length_of_stay"]; I.gender[p] = q["gender"] == "A" ? 0 : 1; I.age[p] = am[q["age_group"]];
    for (auto& x : q["workload_produced"]) I.wl[p].push_back(x);
    for (auto& x : q["skill_level_required"]) I.sk[p].push_back(x);
    if (p < I.P) {
      I.mand[p] = q["mandatory"]; I.rel[p] = q["surgery_release_day"];
      I.last[p] = I.mand[p] ? (int)q["surgery_due_day"] : I.D - 1;
      I.dur[p] = q["surgery_duration"]; I.surg[p] = um[q["surgeon_id"]];
      for (auto& x : q["incompatible_room_ids"]) I.roomOK[p][rm[x]] = 0;
    } else I.occRoom[p] = rm[q["room_id"]];
    for (int r = 0; r < I.R; r++) if (I.roomOK[p][r]) I.okRooms[p].push_back(r);
  }
  I.N = j["nurses"].size();
  I.maxLoad.assign(I.N * I.S, -1); I.workers.resize(I.S);
  map<string,int> sm; for (int i = 0; i < 3; i++) sm[I.shiftNames[i]] = i;
  for (int n = 0; n < I.N; n++) {
    auto& q = j["nurses"][n]; I.nurseId.push_back(q["id"]); I.nsk.push_back(q["skill_level"]);
    for (auto& ws : q["working_shifts"]) {
      int s = (int)ws["day"] * 3 + sm[ws["shift"]];
      I.maxLoad[n * I.S + s] = ws["max_load"]; I.workers[s].push_back(n);
    }
  }
}

struct State {
  int D, S, R, T, U, N, P, PO, A, L;
  vector<int> adm, room, ot;
  vector<int> rdCnt, rdG, rdAge; vector<vector<int>> rdList;
  vector<int> rsW, rsSk, rn;
  vector<int> nload, nc, dist;
  vector<int> otl, sl, sot, sdist;
  ll cost = 0;
  ll hs = HARD;
  mt19937_64 rng;
  bool otFeasible() const {
    for (int i = 0; i < T * D; i++) if (otl[i] > I.otAvail[i]) return false;
    for (int i = 0; i < U * D; i++) if (sl[i] > I.surgMax[i]) return false;
    return true;
  }

  void init(uint64_t seed) {
    rng.seed(seed);
    D = I.D; S = I.S; R = I.R; T = I.T; U = I.U; N = I.N; P = I.P; PO = I.PO; A = I.A; L = I.L;
    adm.assign(PO, -1); room.assign(PO, -1); ot.assign(PO, -1);
    rdCnt.assign(R * D, 0); rdG.assign(R * D * 2, 0); rdAge.assign(R * D * A, 0); rdList.assign(R * D, {});
    rsW.assign(R * S, 0); rsSk.assign(R * S * L, 0); rn.assign(R * S, -1);
    nload.assign(N * S, 0); nc.assign(PO * N, 0); dist.assign(PO, 0);
    otl.assign(T * D, 0); sl.assign(U * D, 0); sot.assign(U * D * T, 0); sdist.assign(U * D, 0);
    cost = 0;
    for (int r = 0; r < R; r++) for (int s = 0; s < S; s++)
      if (!I.workers[s].empty()) rn[r * S + s] = I.workers[s][rng() % I.workers[s].size()];
    for (int p = 0; p < P; p++) cost += I.mand[p] ? HARD * 10 : I.wUnsch;
    for (int p = P; p < PO; p++) { adm[p] = 0; room[p] = I.occRoom[p]; cost += addRoom(p, 0, room[p], 1); }
  }
  inline ll rdCost(int i) const {
    int c = rdCnt[i]; if (!c) return 0;
    ll v = 0; int r = i / D;
    if (c > I.cap[r]) v += HARD * (c - I.cap[r]);
    v += HARD * min(rdG[2 * i], rdG[2 * i + 1]);
    int mn = -1, mx = -1;
    for (int a = 0; a < A; a++) if (rdAge[i * A + a]) { if (mn < 0) mn = a; mx = a; }
    v += (ll)I.wAge * (mx - mn);
    return v;
  }
  inline ll nCost(int n, int s) const {
    int e = nload[n * S + s] - I.maxLoad[n * S + s];
    return e > 0 ? (ll)e * I.wExc : 0;
  }
  inline ll rsSkill(int i) const {
    int n = rn[i]; if (n < 0) return 0; int k = I.nsk[n]; ll v = 0;
    for (int l = k + 1; l < L; l++) v += (ll)(l - k) * rsSk[i * L + l];
    return v * I.wSkill;
  }
  ll addRoom(int p, int d, int r, int sg) {
    ll delta = 0; int e = min(d + I.los[p], D);
    const int* wl = I.wl[p].data(); const int* sk = I.sk[p].data();
    for (int k = d; k < e; k++) {
      int i = r * D + k;
      delta -= rdCost(i);
      rdCnt[i] += sg; rdG[2 * i + I.gender[p]] += sg; rdAge[i * A + I.age[p]] += sg;
      delta += rdCost(i);
      if (sg > 0) rdList[i].push_back(p);
      else { auto& v = rdList[i]; for (size_t z = 0; z < v.size(); z++) if (v[z] == p) { v[z] = v.back(); v.pop_back(); break; } }
      for (int j = 0; j < 3; j++) {
        int s = k * 3 + j, idx = (k - d) * 3 + j, rsi = r * S + s;
        int w = wl[idx], l = sk[idx], n = rn[rsi];
        rsW[rsi] += sg * w; rsSk[rsi * L + l] += sg;
        if (n < 0) { delta += sg * HARD; continue; }
        delta -= nCost(n, s); nload[n * S + s] += sg * w; delta += nCost(n, s);
        int ex = l - I.nsk[n]; if (ex > 0) delta += (ll)sg * ex * I.wSkill;
        int& c = nc[p * N + n];
        if (sg > 0) { if (c++ == 0) { dist[p]++; delta += I.wCont; } }
        else { if (--c == 0) { dist[p]--; delta -= I.wCont; } }
      }
    }
    return delta;
  }
  inline ll otCost(int i) const {
    int l = otl[i]; if (!l) return 0;
    ll v = I.wOpen; int av = I.otAvail[i]; if (l > av) v += hs * (l - av); return v;
  }
  inline ll sCost(int i) const {
    ll v = 0; int l = sl[i], m = I.surgMax[i]; if (l > m) v += hs * (l - m);
    if (sdist[i] > 1) v += (ll)I.wTrans * (sdist[i] - 1); return v;
  }
  ll addSurg(int p, int d, int t, int sg) {
    ll delta = 0; int oi = t * D + d, u = I.surg[p], si = u * D + d;
    delta -= otCost(oi) + sCost(si);
    otl[oi] += sg * I.dur[p]; sl[si] += sg * I.dur[p];
    int& c = sot[si * T + t];
    if (sg > 0) { if (c++ == 0) sdist[si]++; } else { if (--c == 0) sdist[si]--; }
    delta += otCost(oi) + sCost(si);
    return delta;
  }
  ll place(int p, int d, int r, int t) {
    ll delta = addRoom(p, d, r, 1) + addSurg(p, d, t, 1);
    delta -= I.mand[p] ? HARD * 10 : I.wUnsch;
    delta += (ll)I.wDelay * (d - I.rel[p]);
    adm[p] = d; room[p] = r; ot[p] = t; cost += delta; return delta;
  }
  ll unplace(int p) {
    int d = adm[p];
    ll delta = addRoom(p, d, room[p], -1) + addSurg(p, d, ot[p], -1);
    delta += I.mand[p] ? HARD * 10 : I.wUnsch;
    delta -= (ll)I.wDelay * (d - I.rel[p]);
    adm[p] = -1; room[p] = -1; ot[p] = -1; cost += delta; return delta;
  }
  ll setNurse(int r, int s, int n2) {
    int rsi = r * S + s, n1 = rn[rsi];
    if (n1 == n2) return 0;
    ll delta = 0; int W = rsW[rsi];
    delta -= rsSkill(rsi);
    delta -= nCost(n1, s); nload[n1 * S + s] -= W; delta += nCost(n1, s);
    delta -= nCost(n2, s); nload[n2 * S + s] += W; delta += nCost(n2, s);
    rn[rsi] = n2;
    delta += rsSkill(rsi);
    for (int p : rdList[r * D + s / 3]) {
      if (--nc[p * N + n1] == 0) { dist[p]--; delta -= I.wCont; }
      if (nc[p * N + n2]++ == 0) { dist[p]++; delta += I.wCont; }
    }
    cost += delta; return delta;
  }
  int bestOT(int p, int d) {
    ll best = LLONG_MAX; int bt = 0;
    for (int t = 0; t < T; t++) {
      ll dl = addSurg(p, d, t, 1); addSurg(p, d, t, -1);
      if (dl < best || (dl == best && rng() % 2)) { best = dl; bt = t; }
    }
    return bt;
  }
  ll fullCost() const { // recompute from scratch for checking
    ll c = 0;
    for (int i = 0; i < R * D; i++) c += rdCost(i);
    for (int i = 0; i < R * S; i++) c += rsSkill(i);
    for (int n = 0; n < N; n++) for (int s = 0; s < S; s++) if (I.maxLoad[n * S + s] >= 0) c += nCost(n, s);
    for (int p = 0; p < PO; p++) c += (ll)dist[p] * I.wCont;
    for (int i = 0; i < T * D; i++) c += otCost(i);
    for (int i = 0; i < U * D; i++) c += sCost(i);
    for (int p = 0; p < P; p++) {
      if (adm[p] < 0) c += I.mand[p] ? HARD * 10 : I.wUnsch;
      else c += (ll)I.wDelay * (adm[p] - I.rel[p]);
    }
    return c;
  }
};

struct Sol { vector<int> adm, room, ot, rn; ll cost; };

Sol snapshot(const State& st) { return Sol{st.adm, st.room, st.ot, st.rn, st.cost}; }

void writeSol(const Sol& s, const string& fn) {
  json out; out["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json q; q["id"] = I.patId[p];
    if (s.adm[p] < 0) q["admission_day"] = "none";
    else { q["admission_day"] = s.adm[p]; q["room"] = I.roomId[s.room[p]]; q["operating_theater"] = I.otId[s.ot[p]]; }
    out["patients"].push_back(q);
  }
  // occupancy
  vector<int> occ(I.R * I.D, 0);
  for (int p = 0; p < I.PO; p++) {
    int d = p < I.P ? s.adm[p] : 0, r = p < I.P ? s.room[p] : I.occRoom[p];
    if (d < 0) continue;
    for (int k = d; k < min(I.D, d + I.los[p]); k++) occ[r * I.D + k]++;
  }
  out["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json q; q["id"] = I.nurseId[n]; q["assignments"] = json::array();
    for (int sh = 0; sh < I.S; sh++) {
      if (I.maxLoad[n * I.S + sh] < 0) continue;
      json a; a["day"] = sh / 3; a["shift"] = I.shiftNames[sh % 3]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (s.rn[r * I.S + sh] == n && occ[r * I.D + sh / 3] > 0) a["rooms"].push_back(I.roomId[r]);
      q["assignments"].push_back(a);
    }
    out["nurses"].push_back(q);
  }
  ofstream f(fn); f << out.dump(1) << endl;
}

using Clock = chrono::steady_clock;
Clock::time_point T0;
double elapsed() { return chrono::duration<double>(Clock::now() - T0).count(); }

void greedyInit(State& st) {
  vector<int> order(I.P); iota(order.begin(), order.end(), 0);
  shuffle(order.begin(), order.end(), st.rng);
  stable_sort(order.begin(), order.end(), [](int a, int b) {
    if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b];
    return I.last[a] - I.rel[a] < I.last[b] - I.rel[b]; });
  for (int p : order) {
    ll best = 0; int bd = -1, br = -1, bt = -1;
    for (int d = I.rel[p]; d <= I.last[p]; d++)
      for (int r : I.okRooms[p])
        for (int t = 0; t < I.T; t++) {
          ll dl = st.place(p, d, r, t); st.unplace(p);
          if (dl < best) { best = dl; bd = d; br = r; bt = t; }
        }
    if (bd >= 0) st.place(p, bd, br, bt);
  }
}

struct Undo { int type, a, b, c, d; }; // type0: nurse (r,s,old) ; type1: patient p old (d,r,t)

int PP = 40; bool ADAPT = true;
void runSA(State& st, double tEnd, Sol& best, double Tstart, double Tend) {
  vector<Undo> undo;
  vector<vector<int>> bySurg(I.U);
  for (int p = 0; p < I.P; p++) bySurg[I.surg[p]].push_back(p);
  auto rollback = [&]() {
    for (int i = (int)undo.size() - 1; i >= 0; i--) {
      auto& u = undo[i];
      if (u.type == 0) st.setNurse(u.a, u.b, u.c);
      else { if (st.adm[u.a] >= 0) st.unplace(u.a); if (u.b >= 0) st.place(u.a, u.b, u.c, u.d); }
    }
  };
  auto movePat = [&](int p, int d, int r, int t) {
    undo.push_back({1, p, st.adm[p], st.room[p], st.ot[p]});
    if (st.adm[p] >= 0) st.unplace(p);
    if (d >= 0) { if (t < 0) t = st.bestOT(p, d); st.place(p, d, r, t); }
  };
  auto chNurse = [&](int r, int s, int n) {
    undo.push_back({0, r, s, st.rn[r * I.S + s], 0});
    st.setNurse(r, s, n);
  };
  double tStart = elapsed();
  double temp = Tstart;
  long long it = 0;
  uniform_real_distribution<double> U01(0, 1);
  auto& rng = st.rng;
  while (true) {
    if ((it & 4095) == 0 && ADAPT) {
      bool f = st.otFeasible();
      ll nh = st.hs;
      if (f) nh = max<ll>(10, (ll)(st.hs * 0.9)); else nh = min<ll>(HARD, (ll)(st.hs * 1.1) + 1);
      if (nh != st.hs) { st.hs = nh; st.cost = st.fullCost(); }
    }
    if ((it & 1023) == 0) {
      double el = elapsed();
      if (el >= tEnd) break;
      double frac = (el - tStart) / max(1e-9, tEnd - tStart);
      temp = Tstart * pow(Tend / Tstart, frac);
    }
    it++;
    undo.clear();
    ll before = st.cost;
    int mv = rng() % 100;
    if (mv < PP) {
      int p = rng() % I.P;
      int lo = I.rel[p], hi = I.last[p];
      auto rr = [&]() { return I.okRooms[p][rng() % I.okRooms[p].size()]; };
      if (st.adm[p] < 0) {
        if (rng() % 2) { int d = lo + rng() % (hi - lo + 1); movePat(p, d, rr(), -1); }
        else {
          auto& V = bySurg[I.surg[p]];
          int q = rng() % 2 ? V[rng() % V.size()] : (int)(rng() % I.P);
          if (q == p || st.adm[q] < 0 || I.mand[q]) continue;
          int d = st.adm[q], r = st.room[q], t = st.ot[q];
          if (d < lo || d > hi || rng() % 4 == 0) d = lo + rng() % (hi - lo + 1);
          if (!I.roomOK[p][r] || rng() % 4 == 0) r = rr();
          movePat(q, -1, -1, -1);
          if (d != st.adm[q] || rng() % 2) t = -1;
          movePat(p, d, r, t);
        }
      } else {
        int k = rng() % 100;
        if (k < 25) movePat(p, st.adm[p], rr(), st.ot[p]);
        else if (k < 50) {
          int d = lo + rng() % (hi - lo + 1);
          int r = rng() % 2 ? st.room[p] : rr();
          int x = rng() % 3;
          movePat(p, d, r, x == 0 ? st.ot[p] : x == 1 ? (int)(rng() % I.T) : -1);
        } else if (k < 60) {
          int d = st.adm[p] + (rng() % 2 ? 1 : -1); if (d < lo || d > hi) continue;
          movePat(p, d, st.room[p], rng() % 2 ? st.ot[p] : -1);
        } else if (k < 72) movePat(p, st.adm[p], st.room[p], rng() % 2 ? (int)(rng() % I.T) : -1);
        else if (k < 77) { if (I.mand[p]) continue; movePat(p, -1, -1, -1); }
        else {
          int q = (rng() % 2) ? (int)(rng() % I.P) : bySurg[I.surg[p]][rng() % bySurg[I.surg[p]].size()];
          if (q == p || st.adm[q] < 0) continue;
          int rp = st.room[p], rq = st.room[q];
          if (k < 90) {
            if (rp == rq || !I.roomOK[p][rq] || !I.roomOK[q][rp]) continue;
            int dq = st.adm[q], tq = st.ot[q];
            movePat(p, st.adm[p], rq, st.ot[p]); movePat(q, dq, rp, tq);
          } else {
            // swap admission days (and theaters) if feasible windows
            int dp = st.adm[p], dq = st.adm[q];
            if (dp == dq || dq < I.rel[p] || dq > I.last[p] || dp < I.rel[q] || dp > I.last[q]) continue;
            int tp = st.ot[p], tq = st.ot[q];
            movePat(p, dq, rp, tq); movePat(q, dp, rq, tp);
          }
        }
      }
    } else {
      int r = rng() % I.R, s = rng() % I.S;
      if (st.rdCnt[r * I.D + s / 3] == 0) continue;
      auto& W = I.workers[s]; if (W.empty()) continue;
      int k = rng() % 100;
      if (k < 35) chNurse(r, s, W[rng() % W.size()]);
      else if (k < 50) {
        int r2 = rng() % I.R; if (r2 == r) continue;
        int len = 2 + rng() % 7;
        for (int i = 0; i < len; i++) {
          int s2 = s + 3 * i; if (s2 >= I.S) break;
          int n1 = st.rn[r * I.S + s2], n2 = st.rn[r2 * I.S + s2];
          if (n1 == n2) continue;
          chNurse(r, s2, n2); chNurse(r2, s2, n1);
        }
        if (undo.empty()) continue;
      } else if (k < 70) {
        int r2 = rng() % I.R; if (r2 == r) continue;
        int n1 = st.rn[r * I.S + s], n2 = st.rn[r2 * I.S + s];
        if (n1 == n2) continue;
        chNurse(r, s, n2); chNurse(r2, s, n1);
      } else {
        // propagate nurse n over consecutive shifts in room r
        int n = (k < 85) ? st.rn[r * I.S + s] : W[rng() % W.size()];
        int len = 1 + rng() % 6;
        int dir = rng() % 2 ? 1 : -1;
        if (k >= 85) chNurse(r, s, n);
        for (int i = 1; i <= len; i++) {
          int s2 = s + dir * 3 * i; if (s2 < 0 || s2 >= I.S) break;
          if (I.maxLoad[n * I.S + s2] < 0) break;
          if (st.rdCnt[r * I.D + s2 / 3] == 0) break;
          chNurse(r, s2, n);
        }
        if (undo.empty()) continue;
      }
    }
    ll delta = st.cost - before;
    if (delta <= 0 || U01(rng) < exp(-delta / temp)) {
      if (st.cost < best.cost && (st.hs == HARD || st.otFeasible())) best = snapshot(st);
    } else rollback();
  }
  if (st.hs != HARD) { st.hs = HARD; st.cost = st.fullCost(); }
  cerr << "iters " << it << " cur " << st.cost << " best " << best.cost << endl;
}

int main(int argc, char** argv) {
  T0 = Clock::now();
  if (argc < 5) { cerr << "usage: ihtp inst sol time seed\n"; return 1; }
  string inF = argv[1], outF = argv[2]; double tl = atof(argv[3]); uint64_t seed = atoll(argv[4]);
  readInst(inF);
  double tEnd = max(1.0, tl - max(1.0, tl * 0.02) - 0.5);
  int NT = 4; if (argc > 7) PP = atoi(argv[7]); if (argc > 9) ADAPT = atoi(argv[9]);
  double TS = argc > 5 ? atof(argv[5]) : 80.0, TE = argc > 6 ? atof(argv[6]) : 0.4;
  vector<Sol> bests(NT);
  vector<double> fr = {0.0, 0.7, 0.9, 1.0};
  if (argc > 8 && atof(argv[8]) >= 1.0) fr = {0.0, 1.0};
  double tStart0 = elapsed();
  vector<State> states(NT);
  for (size_t seg = 0; seg + 1 < fr.size(); seg++) {
    double ta = tStart0 + (tEnd - tStart0) * fr[seg], tb = tStart0 + (tEnd - tStart0) * fr[seg + 1];
    double Ta = TS * pow(TE / TS, fr[seg]), Tb = TS * pow(TE / TS, fr[seg + 1]);
    (void)ta;
    Sol g;
    if (seg > 0) {
      int b0 = 0; for (int k = 1; k < NT; k++) if (bests[k].cost < bests[b0].cost) b0 = k;
      cerr << "seg " << seg << " best " << bests[b0].cost << endl;
      g = bests[b0];
    }
    vector<thread> th;
    for (int k = 0; k < NT; k++) th.emplace_back([&, k, seg]() {
      State& st = states[k];
      st.init(seed * 1000003ULL + k * 7919ULL + seg * 104729ULL + 1);
      if (seg == 0) { greedyInit(st); bests[k] = snapshot(st); }
      else {
        for (int r = 0; r < I.R; r++) for (int s = 0; s < I.S; s++) if (g.rn[r * I.S + s] >= 0) st.setNurse(r, s, g.rn[r * I.S + s]);
        for (int p = 0; p < I.P; p++) if (g.adm[p] >= 0) st.place(p, g.adm[p], g.room[p], g.ot[p]);
      }
      Sol best = snapshot(st);
      runSA(st, tb, best, Ta, Tb);
      if (best.cost < bests[k].cost) bests[k] = best;
      ll fc = st.fullCost();
      if (fc != st.cost) cerr << "COST MISMATCH thread " << k << " inc=" << st.cost << " full=" << fc << endl;
    });
    for (auto& t : th) t.join();
  }
  int bi = 0; for (int k = 1; k < NT; k++) if (bests[k].cost < bests[bi].cost) bi = k;
  for (int k = 0; k < NT; k++) cerr << "thread " << k << " best " << bests[k].cost << endl;
  writeSol(bests[bi], outF);
  cerr << "final cost " << bests[bi].cost << " time " << elapsed() << endl;
  return 0;
}
