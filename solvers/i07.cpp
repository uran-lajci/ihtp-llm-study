// IHTP solver: simulated annealing with incremental evaluation, 4 threads.
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

struct Input {
  int D, S, T, P, O, Q, R, N, OT, U, L, A;
  int w_age, w_sk, w_cont, w_wl, w_open, w_tr, w_delay, w_unsch;
  vector<string> shiftNames, ageNames;
  // persons 0..P-1 patients, P..Q-1 occupants
  vector<string> pid; vector<int> gender, age, los; vector<vector<int>> wl, sk;
  vector<int> mand, rel, last, dur, surg, occRoom;
  vector<vector<int>> compRooms;
  vector<string> rid; vector<int> cap;
  vector<string> nid; vector<int> nskill; vector<vector<int>> nmax; // -1 not working
  vector<vector<int>> avail; // per shift nurses
  vector<string> tid; vector<vector<int>> otAvail;
  vector<string> uid; vector<vector<int>> uMax;
  void read(const string& f) {
    ifstream is(f); json j; is >> j;
    auto& w = j["weights"];
    w_age = w["room_mixed_age"]; w_sk = w["room_nurse_skill"]; w_cont = w["continuity_of_care"];
    w_wl = w["nurse_eccessive_workload"]; w_open = w["open_operating_theater"]; w_tr = w["surgeon_transfer"];
    w_delay = w["patient_delay"]; w_unsch = w["unscheduled_optional"];
    D = j["days"]; L = j["skill_levels"];
    for (auto& x : j["shift_types"]) shiftNames.push_back(x);
    for (auto& x : j["age_groups"]) ageNames.push_back(x);
    S = shiftNames.size(); T = D * S; A = ageNames.size();
    auto findAge = [&](const string& s) { for (int i = 0; i < A; i++) if (ageNames[i] == s) return i; return 0; };
    map<string,int> rmap, umap, smap;
    for (int i = 0; i < S; i++) smap[shiftNames[i]] = i;
    for (auto& r : j["rooms"]) { rmap[r["id"]] = rid.size(); rid.push_back(r["id"]); cap.push_back(r["capacity"]); }
    R = rid.size();
    for (auto& u : j["surgeons"]) { umap[u["id"]] = uid.size(); uid.push_back(u["id"]); vector<int> m; for (auto& x : u["max_surgery_time"]) m.push_back(x); uMax.push_back(m); }
    U = uid.size();
    for (auto& t : j["operating_theaters"]) { tid.push_back(t["id"]); vector<int> m; for (auto& x : t["availability"]) m.push_back(x); otAvail.push_back(m); }
    OT = tid.size();
    P = j["patients"].size(); O = j["occupants"].size(); Q = P + O;
    for (auto& p : j["patients"]) {
      pid.push_back(p["id"]); gender.push_back(p["gender"] == "A" ? 0 : 1); age.push_back(findAge(p["age_group"]));
      los.push_back(p["length_of_stay"]);
      vector<int> a, b; for (auto& x : p["workload_produced"]) a.push_back(x); for (auto& x : p["skill_level_required"]) b.push_back(x);
      wl.push_back(a); sk.push_back(b);
      bool m = p["mandatory"]; mand.push_back(m); rel.push_back(p["surgery_release_day"]);
      last.push_back(m ? (int)p["surgery_due_day"] : D - 1);
      dur.push_back(p["surgery_duration"]); surg.push_back(umap[p["surgeon_id"]]);
      vector<bool> inc(R, false);
      if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
        for (auto& x : p["incompatible_room_ids"]) inc[rmap[x]] = true;
      vector<int> cr; for (int r = 0; r < R; r++) if (!inc[r]) cr.push_back(r);
      if (cr.empty()) cr.push_back(0);
      if (last.back() < rel.back()) last.back() = rel.back();
      if (rel.back() > D - 1) rel.back() = last.back() = D - 1;
      compRooms.push_back(cr); occRoom.push_back(-1);
    }
    for (auto& p : j["occupants"]) {
      pid.push_back(p["id"]); gender.push_back(p["gender"] == "A" ? 0 : 1); age.push_back(findAge(p["age_group"]));
      los.push_back(p["length_of_stay"]);
      vector<int> a, b; for (auto& x : p["workload_produced"]) a.push_back(x); for (auto& x : p["skill_level_required"]) b.push_back(x);
      wl.push_back(a); sk.push_back(b);
      mand.push_back(1); rel.push_back(0); last.push_back(0); dur.push_back(0); surg.push_back(-1);
      compRooms.push_back({}); occRoom.push_back(rmap[p["room_id"]]);
    }
    avail.assign(T, {});
    for (auto& n : j["nurses"]) {
      int id = nid.size(); nid.push_back(n["id"]); nskill.push_back(n["skill_level"]);
      vector<int> m(T, -1);
      for (auto& ws : n["working_shifts"]) { int s = (int)ws["day"] * S + smap[ws["shift"]]; m[s] = ws["max_load"]; avail[s].push_back(id); }
      nmax.push_back(m);
    }
    N = nid.size();
    surgPat.assign(U, {});
    for (int p = 0; p < P; p++) surgPat[surg[p]].push_back(p);
  }
  vector<vector<int>> surgPat;
};
Input in;
ll HW = 3000;

struct Sol {
  vector<int> adm, room, ot; vector<vector<int>> rsN;
};

struct State {
  vector<int> adm, room, ot;
  vector<vector<int>> rsN, rdCnt, rdA, rdB, rsLoad, nLoad, otLoad, otCnt, uLoad, uDist;
  vector<vector<vector<int>>> rdAge, rsHist, uOt, rdList, pnc0;
  vector<vector<int>> pnc; vector<int> pDist;
  ll hard = 0, soft = 0;
  mt19937_64 rng;
  int rnd(int n) { return (int)(rng() % (unsigned long long)n); }
  double rnd01() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }

  void alloc() {
    int D = in.D, T = in.T, R = in.R;
    adm.assign(in.Q, -1); room.assign(in.Q, -1); ot.assign(in.Q, -1);
    rsN.assign(R, vector<int>(T, -1));
    rdCnt.assign(R, vector<int>(D, 0)); rdA = rdCnt; rdB = rdCnt;
    rsLoad.assign(R, vector<int>(T, 0)); nLoad.assign(in.N, vector<int>(T, 0));
    otLoad.assign(in.OT, vector<int>(D, 0)); otCnt = otLoad; uLoad.assign(in.U, vector<int>(D, 0)); uDist = uLoad;
    rdAge.assign(R, vector<vector<int>>(D, vector<int>(in.A, 0)));
    rsHist.assign(R, vector<vector<int>>(T, vector<int>(in.L + 1, 0)));
    uOt.assign(in.U, vector<vector<int>>(D, vector<int>(in.OT, 0)));
    rdList.assign(R, vector<vector<int>>(D));
    pnc.assign(in.Q, vector<int>(in.N, 0)); pDist.assign(in.Q, 0);
    hard = 0; soft = 0;
  }
  void loadSol(const Sol& so) {
    alloc();
    rsN = so.rsN;
    for (int p = 0; p < in.P; p++) { if (in.mand[p]) hard += 1; else soft += in.w_unsch; }
    for (int q = in.P; q < in.Q; q++) { adm[q] = 0; room[q] = in.occRoom[q]; addPerson(q); }
    for (int p = 0; p < in.P; p++) if (so.adm[p] >= 0) { adm[p] = so.adm[p]; room[p] = so.room[p]; ot[p] = so.ot[p]; addPerson(p); }
  }
  void init(uint64_t seed) {
    rng.seed(seed);
    alloc();
    int R = in.R, T = in.T;
    // nurses: random per room-shift, try keep same nurse
    for (int r = 0; r < R; r++) for (int s = 0; s < T; s++) {
      int prev = s >= in.S ? rsN[r][s - in.S] : -1;
      if (prev >= 0 && in.nmax[prev][s] >= 0) rsN[r][s] = prev;
      else { if (in.avail[s].empty()) { fprintf(stderr, "no nurse in shift %d\n", s); rsN[r][s] = 0; } else rsN[r][s] = in.avail[s][rnd(in.avail[s].size())]; }
    }
    // unscheduled optional patients cost
    for (int p = 0; p < in.P; p++) { if (in.mand[p]) hard += 1; else soft += in.w_unsch; }
    for (int q = in.P; q < in.Q; q++) { adm[q] = 0; room[q] = in.occRoom[q]; addPerson(q); }
    for (int p = 0; p < in.P; p++) if (in.mand[p]) {
      adm[p] = in.rel[p] + rnd(in.last[p] - in.rel[p] + 1);
      room[p] = in.compRooms[p][rnd(in.compRooms[p].size())];
      ot[p] = rnd(in.OT); addPerson(p);
    }
  }
  inline ll eval() const { return soft + HW * hard; }
  inline void rdCost(int r, int d, ll& h, ll& s) {
    int c = rdCnt[r][d];
    h += max(0, c - in.cap[r]) + min(rdA[r][d], rdB[r][d]);
    if (c > 0) { int mn = 0, mx = in.A - 1; while (rdAge[r][d][mn] == 0) mn++; while (rdAge[r][d][mx] == 0) mx--; s += in.w_age * (mx - mn); }
  }
  inline ll nCost(int n, int s) { return in.w_wl * (ll)max(0, nLoad[n][s] - in.nmax[n][s]); }
  // sign = +1 add, -1 remove
  void personUpd(int p, int sign) {
    int a = adm[p], r = room[p];
    int end = min(in.D, a + in.los[p]);
    for (int d = a; d < end; d++) {
      ll h0 = 0, s0 = 0, h1 = 0, s1 = 0;
      rdCost(r, d, h0, s0);
      rdCnt[r][d] += sign; (in.gender[p] ? rdB : rdA)[r][d] += sign; rdAge[r][d][in.age[p]] += sign;
      if (sign > 0) rdList[r][d].push_back(p);
      else { auto& v = rdList[r][d]; for (size_t i = 0; i < v.size(); i++) if (v[i] == p) { v[i] = v.back(); v.pop_back(); break; } }
      rdCost(r, d, h1, s1);
      hard += h1 - h0; soft += s1 - s0;
      for (int k = 0; k < in.S; k++) {
        int s = d * in.S + k, ls = (d - a) * in.S + k;
        int n = rsN[r][s]; int w = in.wl[p][ls], sl = in.sk[p][ls];
        ll c0 = nCost(n, s); nLoad[n][s] += sign * w; soft += nCost(n, s) - c0;
        rsLoad[r][s] += sign * w; rsHist[r][s][sl] += sign;
        soft += sign * in.w_sk * max(0, sl - in.nskill[n]);
        int& pc = pnc[p][n];
        if (sign > 0) { if (pc++ == 0) { pDist[p]++; soft += in.w_cont; } }
        else { if (--pc == 0) { pDist[p]--; soft -= in.w_cont; } }
      }
    }
    if (p < in.P) {
      int t = ot[p], u = in.surg[p], du = in.dur[p];
      ll before = max(0, otLoad[t][a] - in.otAvail[t][a]) + max(0, uLoad[u][a] - in.uMax[u][a]);
      ll sb = in.w_open * (otCnt[t][a] > 0) + in.w_tr * max(0, uDist[u][a] - 1);
      otLoad[t][a] += sign * du; uLoad[u][a] += sign * du; otCnt[t][a] += sign;
      int& uo = uOt[u][a][t];
      if (sign > 0) { if (uo++ == 0) uDist[u][a]++; } else { if (--uo == 0) uDist[u][a]--; }
      ll after = max(0, otLoad[t][a] - in.otAvail[t][a]) + max(0, uLoad[u][a] - in.uMax[u][a]);
      ll sa = in.w_open * (otCnt[t][a] > 0) + in.w_tr * max(0, uDist[u][a] - 1);
      hard += after - before; soft += sa - sb;
      // patient-level
      ll pc = in.w_delay * (ll)(a - in.rel[p]);
      if (sign > 0) { soft += pc; if (in.mand[p]) hard -= 1; else soft -= in.w_unsch; }
      else { soft -= pc; if (in.mand[p]) hard += 1; else soft += in.w_unsch; }
    }
  }
  void addPerson(int p) { personUpd(p, +1); }
  void removePerson(int p) { personUpd(p, -1); }
  void setNurse(int r, int s, int n1) {
    int n0 = rsN[r][s]; if (n0 == n1) return;
    int Ld = rsLoad[r][s];
    if (Ld) {
      ll c0 = nCost(n0, s) + nCost(n1, s);
      nLoad[n0][s] -= Ld; nLoad[n1][s] += Ld;
      soft += nCost(n0, s) + nCost(n1, s) - c0;
    }
    auto& h = rsHist[r][s];
    int k0 = in.nskill[n0], k1 = in.nskill[n1];
    for (int l = 0; l <= in.L; l++) if (h[l]) soft += (ll)in.w_sk * h[l] * (max(0, l - k1) - max(0, l - k0));
    rsN[r][s] = n1;
    int d = s / in.S;
    for (int q : rdList[r][d]) {
      if (--pnc[q][n0] == 0) { pDist[q]--; soft -= in.w_cont; }
      if (pnc[q][n1]++ == 0) { pDist[q]++; soft += in.w_cont; }
    }
  }
  Sol get() { return Sol{adm, room, ot, rsN}; }
};

void writeSol(const Sol& so, const string& f) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < in.P; p++) {
    json x; x["id"] = in.pid[p];
    if (so.adm[p] < 0) x["admission_day"] = "none";
    else { x["admission_day"] = so.adm[p]; x["room"] = in.rid[so.room[p]]; x["operating_theater"] = in.tid[so.ot[p]]; }
    j["patients"].push_back(x);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < in.N; n++) {
    json x; x["id"] = in.nid[n]; x["assignments"] = json::array();
    for (int s = 0; s < in.T; s++) if (in.nmax[n][s] >= 0) {
      json a; a["day"] = s / in.S; a["shift"] = in.shiftNames[s % in.S]; a["rooms"] = json::array();
      for (int r = 0; r < in.R; r++) if (so.rsN[r][s] == n) a["rooms"].push_back(in.rid[r]);
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  ofstream os(f); os << j.dump(1) << endl;
}

chrono::steady_clock::time_point T0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

mutex mtx; ll globalBest = LLONG_MAX; Sol globalSol; bool haveSol = false;

void worker(uint64_t seed, double tEnd, int tidx) {
  State st; st.init(seed);
  ll cur = st.eval();
  ll best = LLONG_MAX;
  double tStart = elapsed();
  double Tmax = getenv("TMAX") ? atof(getenv("TMAX")) : 15, Tmin = getenv("TMIN") ? atof(getenv("TMIN")) : 0.3;
  double temp = Tmax;
  long long it = 0; double tRestart = tStart, tSched = -1;
  double syncP = getenv("SYNC") ? atof(getenv("SYNC")) : 20, nextSync = syncP;
  vector<pair<int,int>> undoN; // (idx, old nurse)
  vector<array<int,4>> ej;
  while (true) {
    if ((it & 1023) == 0) {
      double t = elapsed();
      if (t > tEnd) break;
      if (tSched < 0 && best != LLONG_MAX) tSched = t;
      double frac = tSched < 0 ? 0 : (t - tSched) / max(1e-3, tEnd - tSched);
      temp = Tmax * pow(Tmin / Tmax, frac);
      if (best == LLONG_MAX && t - tRestart > 30) {
        bool hs; { lock_guard<mutex> lk(mtx); hs = haveSol; }
        if (!hs) { st.init(st.rng()); cur = st.eval(); }
        tRestart = t;
      }
      if (syncP > 0 && t > nextSync) {
        nextSync = t + syncP;
        lock_guard<mutex> lk(mtx);
        if (haveSol && globalBest < best) { st.loadSol(globalSol); cur = st.eval(); best = cur; }
      }
    }
    it++;
    int mv = st.rnd(100);
    if (mv < 45) {
      // patient move
      int p = st.rnd(in.P);
      int oa = st.adm[p], orr = st.room[p], oo = st.ot[p];
      int na, nr, no;
      if (oa < 0) {
        na = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
        nr = in.compRooms[p][st.rnd(in.compRooms[p].size())]; no = st.rnd(in.OT);
      } else {
        if (!in.mand[p] && st.rnd(10) == 0) na = -1, nr = -1, no = -1;
        else {
          na = oa; nr = orr; no = oo;
          int k = st.rnd(5);
          if (k == 0 && st.rnd(2)) { na = oa + (st.rnd(2) ? 1 : -1); if (na < in.rel[p] || na > in.last[p]) continue; }
          else if (k == 0 || k == 3) {
            na = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
            if (st.rnd(2)) {
              int u = in.surg[p];
              for (int tr = 0; tr < 6; tr++) { int d = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1); if (st.uLoad[u][d] + in.dur[p] <= in.uMax[u][d]) { na = d; break; } }
            }
          }
          if (k == 1 || k == 3 || k == 4) nr = in.compRooms[p][st.rnd(in.compRooms[p].size())];
          if (k == 2 || k == 3 || k == 4) no = st.rnd(in.OT);
          if (na != oa && st.rnd(2)) {
            int u = in.surg[p]; int cand[64], nc = 0;
            for (int t = 0; t < in.OT && nc < 64; t++) if (st.uOt[u][na][t] > 0) cand[nc++] = t;
            if (nc == 0) for (int t = 0; t < in.OT && nc < 64; t++) if (st.otCnt[t][na] > 0) cand[nc++] = t;
            if (nc > 0) no = cand[st.rnd(nc)];
          }
          if (na == oa && nr == orr && no == oo) continue;
        }
      }
      if (oa >= 0) st.removePerson(p);
      st.adm[p] = na; st.room[p] = nr; st.ot[p] = no;
      if (na >= 0) st.addPerson(p);
      ll nc = st.eval(); ll dlt = nc - cur;
      if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
      else {
        if (na >= 0) st.removePerson(p);
        st.adm[p] = oa; st.room[p] = orr; st.ot[p] = oo;
        if (oa >= 0) st.addPerson(p);
      }
    } else if (mv < 48) {
      // eject: move p to day d, unscheduling optional patients of same surgeon on d
      int p = st.rnd(in.P);
      if (st.adm[p] < 0) continue;
      int u = in.surg[p];
      int d = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
      if (d == st.adm[p]) continue;
      ej.clear();
      auto& v = in.surgPat[u];
      int start = st.rnd(v.size());
      int oa = st.adm[p], oo = st.ot[p];
      st.removePerson(p);
      for (size_t i = 0; i < v.size() && st.uLoad[u][d] + in.dur[p] > in.uMax[u][d]; i++) {
        int q = v[(start + i) % v.size()];
        if (q == p || in.mand[q] || st.adm[q] != d) continue;
        ej.push_back({q, st.adm[q], st.room[q], st.ot[q]});
        st.removePerson(q); st.adm[q] = -1;
      }
      if (ej.empty()) { st.addPerson(p); continue; }
      st.adm[p] = d; st.ot[p] = ej[0][3];
      st.addPerson(p);
      ll nc = st.eval(); ll dlt = nc - cur;
      if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
      else {
        st.removePerson(p); st.adm[p] = oa; st.ot[p] = oo; st.addPerson(p);
        for (auto& e : ej) { st.adm[e[0]] = e[1]; st.room[e[0]] = e[2]; st.ot[e[0]] = e[3]; st.addPerson(e[0]); }
      }
    } else if (mv < 55) {
      // swap two patients' rooms/day
      int p1 = st.rnd(in.P), p2 = st.rnd(in.P);
      int k = st.rnd(3);
      if (k == 2) { auto& v = in.surgPat[in.surg[p1]]; p2 = v[st.rnd(v.size())]; }
      if (p1 == p2 || st.adm[p1] < 0 || st.adm[p2] < 0) continue;
      int o1 = st.ot[p1], o2 = st.ot[p2];
      if (k == 2) {
        int a1 = st.adm[p1], a2 = st.adm[p2];
        if (a1 == a2) continue;
        if (a2 < in.rel[p1] || a2 > in.last[p1] || a1 < in.rel[p2] || a1 > in.last[p2]) continue;
        st.removePerson(p1); st.removePerson(p2);
        st.adm[p1] = a2; st.adm[p2] = a1; st.ot[p1] = o2; st.ot[p2] = o1;
        st.addPerson(p1); st.addPerson(p2);
        ll nc = st.eval(); ll dlt = nc - cur;
        if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
        else {
          st.removePerson(p1); st.removePerson(p2);
          st.adm[p1] = a1; st.adm[p2] = a2; st.ot[p1] = o1; st.ot[p2] = o2;
          st.addPerson(p1); st.addPerson(p2);
        }
        goto done;
      }
      int r1 = st.room[p1], r2 = st.room[p2], a1 = st.adm[p1], a2 = st.adm[p2];
      if (k == 0) { // swap rooms
        if (r1 == r2) continue;
        if (find(in.compRooms[p1].begin(), in.compRooms[p1].end(), r2) == in.compRooms[p1].end()) continue;
        if (find(in.compRooms[p2].begin(), in.compRooms[p2].end(), r1) == in.compRooms[p2].end()) continue;
      } else {
        if (a1 == a2) continue;
        if (a2 < in.rel[p1] || a2 > in.last[p1] || a1 < in.rel[p2] || a1 > in.last[p2]) continue;
      }
      st.removePerson(p1); st.removePerson(p2);
      if (k == 0) { st.room[p1] = r2; st.room[p2] = r1; } else { st.adm[p1] = a2; st.adm[p2] = a1; }
      st.addPerson(p1); st.addPerson(p2);
      ll nc = st.eval(); ll dlt = nc - cur;
      if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
      else {
        st.removePerson(p1); st.removePerson(p2);
        st.room[p1] = r1; st.room[p2] = r2; st.adm[p1] = a1; st.adm[p2] = a2;
        st.addPerson(p1); st.addPerson(p2);
      }
    } else {
      // nurse move: single or block over consecutive days same shift type
      int r = st.rnd(in.R), s = st.rnd(in.T);
      if (in.avail[s].size() <= 1) continue;
      if (mv >= 86 && mv < 92) {
        // patient-centric continuity move
        int q = st.rnd(in.Q);
        if (st.adm[q] < 0) continue;
        int a = st.adm[q], rr = st.room[q];
        int end = min(in.D, a + in.los[q]);
        int s0 = a * in.S + st.rnd((end - a) * in.S);
        int n;
        if (st.rnd(2)) n = st.rsN[rr][a * in.S + st.rnd((end - a) * in.S)];
        else n = in.avail[s0][st.rnd(in.avail[s0].size())];
        if (in.nmax[n][s0] < 0) continue;
        bool sameType = st.rnd(3) != 0;
        undoN.clear();
        for (int ss = a * in.S; ss < end * in.S; ss++) {
          if (sameType && ss % in.S != s0 % in.S) continue;
          if (in.nmax[n][ss] < 0 || st.rsN[rr][ss] == n) continue;
          undoN.push_back({ss, st.rsN[rr][ss]});
          st.setNurse(rr, ss, n);
        }
        if (undoN.empty()) continue;
        ll nc = st.eval(); ll dlt = nc - cur;
        if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
        else for (int i = (int)undoN.size() - 1; i >= 0; i--) st.setNurse(rr, undoN[i].first, undoN[i].second);
        goto done;
      }
      if (mv >= 97) {
        // two nurses exchange all rooms in shift s
        int n1 = st.rsN[r][s], n2 = in.avail[s][st.rnd(in.avail[s].size())];
        if (n1 == n2) continue;
        undoN.clear();
        for (int r2 = 0; r2 < in.R; r2++) {
          int x = st.rsN[r2][s];
          if (x == n1) { undoN.push_back({r2, x}); st.setNurse(r2, s, n2); }
          else if (x == n2) { undoN.push_back({r2, x}); st.setNurse(r2, s, n1); }
        }
        ll nc = st.eval(); ll dlt = nc - cur;
        if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
        else for (int i = (int)undoN.size() - 1; i >= 0; i--) st.setNurse(undoN[i].first, s, undoN[i].second);
        goto done;
      }
      if (mv >= 92) {
        int r2 = st.rnd(in.R); int n1 = st.rsN[r][s], n2 = st.rsN[r2][s];
        if (n1 == n2) continue;
        st.setNurse(r, s, n2); st.setNurse(r2, s, n1);
        ll nc = st.eval(); ll dlt = nc - cur;
        if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
        else { st.setNurse(r2, s, n2); st.setNurse(r, s, n1); }
        goto done;
      }
      int n;
      if (st.rnd(2)) { int s2 = s + (st.rnd(2) ? in.S : -in.S); if (s2 < 0 || s2 >= in.T) continue; n = st.rsN[r][s2]; if (in.nmax[n][s] < 0) continue; }
      else n = in.avail[s][st.rnd(in.avail[s].size())];
      if (n == st.rsN[r][s]) continue;
      undoN.clear();
      int len = (mv < 80) ? 1 : 1 + st.rnd(7);
      bool sameType = st.rnd(2);
      for (int i = 0; i < len; i++) {
        int ss = sameType ? s + i * in.S : s + i;
        if (ss >= in.T || in.nmax[n][ss] < 0) break;
        undoN.push_back({ss, st.rsN[r][ss]});
        st.setNurse(r, ss, n);
      }
      ll nc = st.eval(); ll dlt = nc - cur;
      if (dlt <= 0 || st.rnd01() < exp(-dlt / temp)) cur = nc;
      else for (int i = (int)undoN.size() - 1; i >= 0; i--) st.setNurse(r, undoN[i].first, undoN[i].second);
    }
    done:
    if (st.hard == 0 && cur < best) {
      if (best == LLONG_MAX && getenv("DBG")) fprintf(stderr, "first feasible t=%.2f cost %lld\n", elapsed(), cur);
      best = cur;
      lock_guard<mutex> lk(mtx);
      if (best < globalBest) { globalBest = best; globalSol = st.get(); haveSol = true; }
    }
  }
  if (getenv("DBG")) {
    ll cap = 0, gen = 0, otv = 0, sv = 0, mu = 0;
    for (int r = 0; r < in.R; r++) for (int d = 0; d < in.D; d++) { cap += max(0, st.rdCnt[r][d] - in.cap[r]); gen += min(st.rdA[r][d], st.rdB[r][d]); }
    for (int t = 0; t < in.OT; t++) for (int d = 0; d < in.D; d++) otv += max(0, st.otLoad[t][d] - in.otAvail[t][d]);
    for (int u = 0; u < in.U; u++) for (int d = 0; d < in.D; d++) sv += max(0, st.uLoad[u][d] - in.uMax[u][d]);
    for (int p = 0; p < in.P; p++) mu += in.mand[p] && st.adm[p] < 0;
    for (int u = 0; u < in.U; u++) for (int d = 0; d < in.D; d++) if (st.uLoad[u][d] > in.uMax[u][d]) {
      fprintf(stderr, "surg %d day %d load %d max %d:", u, d, st.uLoad[u][d], in.uMax[u][d]);
      for (int p = 0; p < in.P; p++) if (st.adm[p] == d && in.surg[p] == u) fprintf(stderr, " p%d[%d,%d]dur%d m%d", p, in.rel[p], in.last[p], in.dur[p], in.mand[p]);
      fprintf(stderr, "\n");
    }
    fprintf(stderr, "hard: cap %lld gen %lld ot %lld surg %lld mand %lld\n", cap, gen, otv, sv, mu);
  }
  lock_guard<mutex> lk(mtx);
  fprintf(stderr, "thread %d seed %llu iters %lld best %lld cur %lld hard %lld\n", tidx, (unsigned long long)seed, it, best, cur, st.hard);
}

int main(int argc, char** argv) {
  T0 = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  string inst = argv[1], out = argv[2]; double tl = atof(argv[3]); uint64_t seed = atoll(argv[4]);
  in.read(inst);
  if (getenv("HW")) HW = atoll(getenv("HW"));
  double tEnd = max(0.5, tl - 2.0 - 0.005 * tl);
  int nth = getenv("NTH") ? atoi(getenv("NTH")) : 4;
  vector<thread> th;
  for (int i = 0; i < nth; i++) th.emplace_back(worker, seed * 1000 + i * 7919 + 1, tEnd, i);
  for (auto& t : th) t.join();
  if (haveSol) { writeSol(globalSol, out); fprintf(stderr, "best %lld\n", globalBest); }
  else {
    fprintf(stderr, "no feasible solution found\n");
    State st; st.init(seed); writeSol(st.get(), out);
  }
  return 0;
}
