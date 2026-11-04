// IHTP solver: greedy construction + simulated annealing, 4 independent threads
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

struct Input {
  int D, S3, SH, P, O, Q, R, T, U, N, A;
  vector<string> shiftNames, pid, oid, rid, tid, nid, ageNames;
  int W_age, W_skill, W_cont, W_exc, W_open, W_tr, W_delay, W_unsch;
  // persons: 0..P-1 patients, P..P+O-1 occupants
  vector<int> gender, age, los, rel, last, dur, surg, mand, occRoom;
  vector<vector<int>> wl, sk;
  vector<vector<char>> incompat;
  vector<int> cap;
  vector<vector<int>> otAvail, surgMax; // [t][d], [u][d]
  vector<int> nskill;
  vector<vector<int>> nmax; // [n][s] -1 if not working
  vector<vector<int>> workN; // [s] -> nurses
  vector<vector<int>> compatRooms; // per patient
  vector<vector<int>> surgPat; // per surgeon
};
Input in;

void readInput(const string& f) {
  ifstream is(f); json j; is >> j;
  in.D = j["days"]; in.SH = j["shift_types"].size(); in.S3 = in.D * in.SH;
  for (auto& s : j["shift_types"]) in.shiftNames.push_back(s);
  for (auto& a : j["age_groups"]) in.ageNames.push_back(a);
  in.A = in.ageNames.size();
  auto& w = j["weights"];
  in.W_age = w["room_mixed_age"]; in.W_skill = w["room_nurse_skill"]; in.W_cont = w["continuity_of_care"];
  in.W_exc = w["nurse_eccessive_workload"]; in.W_open = w["open_operating_theater"]; in.W_tr = w["surgeon_transfer"];
  in.W_delay = w["patient_delay"]; in.W_unsch = w["unscheduled_optional"];
  map<string,int> rmap, tmap, umap, agemap, shmap;
  for (int i = 0; i < in.A; i++) agemap[in.ageNames[i]] = i;
  for (int i = 0; i < in.SH; i++) shmap[in.shiftNames[i]] = i;
  in.R = j["rooms"].size();
  for (int r = 0; r < in.R; r++) { in.rid.push_back(j["rooms"][r]["id"]); rmap[in.rid[r]] = r; in.cap.push_back(j["rooms"][r]["capacity"]); }
  in.T = j["operating_theaters"].size();
  for (int t = 0; t < in.T; t++) { in.tid.push_back(j["operating_theaters"][t]["id"]); tmap[in.tid[t]] = t; in.otAvail.push_back(j["operating_theaters"][t]["availability"].get<vector<int>>()); }
  in.U = j["surgeons"].size();
  for (int u = 0; u < in.U; u++) { umap[j["surgeons"][u]["id"]] = u; in.surgMax.push_back(j["surgeons"][u]["max_surgery_time"].get<vector<int>>()); }
  in.P = j["patients"].size(); in.O = j["occupants"].size(); in.Q = in.P + in.O;
  for (auto& p : j["patients"]) {
    in.pid.push_back(p["id"]);
    in.gender.push_back(p["gender"] == "A" ? 0 : 1);
    in.age.push_back(agemap[p["age_group"]]);
    in.los.push_back(p["length_of_stay"]);
    in.rel.push_back(p["surgery_release_day"]);
    bool m = p["mandatory"]; in.mand.push_back(m);
    in.last.push_back(m ? (int)p["surgery_due_day"] : in.D - 1);
    in.dur.push_back(p["surgery_duration"]);
    in.surg.push_back(umap[p["surgeon_id"]]);
    in.wl.push_back(p["workload_produced"].get<vector<int>>());
    in.sk.push_back(p["skill_level_required"].get<vector<int>>());
    vector<char> inc(in.R, 0);
    if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
      for (auto& x : p["incompatible_room_ids"]) inc[rmap[x]] = 1;
    in.incompat.push_back(inc);
    in.occRoom.push_back(-1);
  }
  for (auto& p : j["occupants"]) {
    in.oid.push_back(p["id"]);
    in.gender.push_back(p["gender"] == "A" ? 0 : 1);
    in.age.push_back(agemap[p["age_group"]]);
    in.los.push_back(p["length_of_stay"]);
    in.rel.push_back(0); in.last.push_back(0); in.mand.push_back(1); in.dur.push_back(0); in.surg.push_back(-1);
    in.wl.push_back(p["workload_produced"].get<vector<int>>());
    in.sk.push_back(p["skill_level_required"].get<vector<int>>());
    in.incompat.push_back(vector<char>(in.R, 0));
    in.occRoom.push_back(rmap[p["room_id"]]);
  }
  in.N = j["nurses"].size();
  in.nmax.assign(in.N, vector<int>(in.S3, -1));
  in.workN.assign(in.S3, {});
  for (int n = 0; n < in.N; n++) {
    auto& x = j["nurses"][n];
    in.nid.push_back(x["id"]); in.nskill.push_back(x["skill_level"]);
    for (auto& ws : x["working_shifts"]) {
      int s = (int)ws["day"] * in.SH + shmap[ws["shift"]];
      in.nmax[n][s] = ws["max_load"];
      in.workN[s].push_back(n);
    }
  }
  in.compatRooms.resize(in.P);
  for (int p = 0; p < in.P; p++) for (int r = 0; r < in.R; r++) if (!in.incompat[p][r]) in.compatRooms[p].push_back(r);
  in.surgPat.assign(in.U, {});
  for (int p = 0; p < in.P; p++) in.surgPat[in.surg[p]].push_back(p);
}

const long long BIGM = 1000000;

struct Sol { vector<int> day, room, ot; vector<int> rsn; long long cost; };

struct State {
  int D, SH, S3, R, T, U, N, A, Q, P;
  vector<int> day, room, ot;
  vector<int> rsn;         // [r*S3+s]
  vector<int> roomCnt, gCnt, ageCnt; // [r*D+d], [(r*D+d)*2+g], [(r*D+d)*A+a]
  vector<vector<int>> rdList; // [r*D+d]
  vector<int> rw;          // [r*S3+s]
  vector<int> load;        // [n*S3+s]
  vector<int> otLoad, otCnt; // [t*D+d]
  vector<int> sLoad, sDist, sot; // [u*D+d], [u*D+d], [(u*D+d)*T+t]
  vector<int> ncnt;        // [q*N+n]
  long long cost = 0;
  mt19937_64 rng;

  int rnd(int n) { return (int)(rng() % (uint64_t)n); }
  double urand() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }

  void init(uint64_t seed) {
    rng.seed(seed);
    D = in.D; SH = in.SH; S3 = in.S3; R = in.R; T = in.T; U = in.U; N = in.N; A = in.A; Q = in.Q; P = in.P;
    day.assign(Q, -1); room.assign(Q, -1); ot.assign(Q, -1);
    rsn.assign(R * S3, -1);
    roomCnt.assign(R * D, 0); gCnt.assign(R * D * 2, 0); ageCnt.assign(R * D * A, 0);
    rdList.assign(R * D, {});
    rw.assign(R * S3, 0); load.assign(N * S3, 0);
    otLoad.assign(T * D, 0); otCnt.assign(T * D, 0);
    sLoad.assign(U * D, 0); sDist.assign(U * D, 0); sot.assign(U * D * T, 0);
    ncnt.assign((size_t)Q * N, 0);
    cost = 0;
    for (int p = 0; p < P; p++) cost += in.mand[p] ? BIGM : in.W_unsch;
    // nurses: random working nurse per room-shift
    for (int s = 0; s < S3; s++) {
      auto& wn = in.workN[s];
      if (wn.empty()) continue;
      int off = rnd(wn.size());
      for (int r = 0; r < R; r++) rsn[r * S3 + s] = wn[(off + r) % wn.size()];
    }
    for (int o = P; o < Q; o++) addPerson(o, 0, in.occRoom[o], -1);
  }

  inline int ageTerm(int rd) {
    int mn = -1, mx = -1;
    for (int a = 0; a < A; a++) if (ageCnt[rd * A + a]) { if (mn < 0) mn = a; mx = a; }
    return mn < 0 ? 0 : mx - mn;
  }
  inline int excess(int n, int s) { int v = load[n * S3 + s] - in.nmax[n][s]; return v > 0 ? v : 0; }

  void addPerson(int p, int d, int r, int t) {
    day[p] = d; room[p] = r; ot[p] = t;
    if (p < P) {
      cost -= in.mand[p] ? BIGM : in.W_unsch;
      cost += (long long)in.W_delay * (d - in.rel[p]);
      int td = t * D + d;
      if (otCnt[td] == 0) cost += in.W_open;
      otCnt[td]++; otLoad[td] += in.dur[p];
      int u = in.surg[p], ud = u * D + d;
      if (sot[ud * T + t] == 0) { if (sDist[ud] >= 1) cost += in.W_tr; sDist[ud]++; }
      sot[ud * T + t]++; sLoad[ud] += in.dur[p];
    }
    int e = min(D, d + in.los[p]);
    int g = in.gender[p], ag = in.age[p];
    const int* wl = in.wl[p].data(); const int* sk = in.sk[p].data();
    int* nc = &ncnt[(size_t)p * N];
    for (int d2 = d; d2 < e; d2++) {
      int rd = r * D + d2;
      int old = ageTerm(rd); ageCnt[rd * A + ag]++; cost += (long long)in.W_age * (ageTerm(rd) - old);
      gCnt[rd * 2 + g]++; roomCnt[rd]++; rdList[rd].push_back(p);
      for (int k = 0; k < SH; k++) {
        int s = d2 * SH + k, rl = s - d * SH;
        int n = rsn[r * S3 + s];
        int w = wl[rl];
        rw[r * S3 + s] += w;
        if (n < 0) continue;
        int o1 = excess(n, s); load[n * S3 + s] += w; cost += (long long)in.W_exc * (excess(n, s) - o1);
        int df = sk[rl] - in.nskill[n]; if (df > 0) cost += (long long)in.W_skill * df;
        if (nc[n]++ == 0) cost += in.W_cont;
      }
    }
  }
  void remPerson(int p) {
    int d = day[p], r = room[p], t = ot[p];
    if (p < P) {
      cost += in.mand[p] ? BIGM : in.W_unsch;
      cost -= (long long)in.W_delay * (d - in.rel[p]);
      int td = t * D + d;
      otCnt[td]--; otLoad[td] -= in.dur[p];
      if (otCnt[td] == 0) cost -= in.W_open;
      int u = in.surg[p], ud = u * D + d;
      sot[ud * T + t]--; sLoad[ud] -= in.dur[p];
      if (sot[ud * T + t] == 0) { sDist[ud]--; if (sDist[ud] >= 1) cost -= in.W_tr; }
    }
    int e = min(D, d + in.los[p]);
    int g = in.gender[p], ag = in.age[p];
    const int* wl = in.wl[p].data(); const int* sk = in.sk[p].data();
    int* nc = &ncnt[(size_t)p * N];
    for (int d2 = d; d2 < e; d2++) {
      int rd = r * D + d2;
      int old = ageTerm(rd); ageCnt[rd * A + ag]--; cost += (long long)in.W_age * (ageTerm(rd) - old);
      gCnt[rd * 2 + g]--; roomCnt[rd]--;
      auto& L = rdList[rd];
      for (size_t i = 0; i < L.size(); i++) if (L[i] == p) { L[i] = L.back(); L.pop_back(); break; }
      for (int k = 0; k < SH; k++) {
        int s = d2 * SH + k, rl = s - d * SH;
        int n = rsn[r * S3 + s];
        int w = wl[rl];
        rw[r * S3 + s] -= w;
        if (n < 0) continue;
        int o1 = excess(n, s); load[n * S3 + s] -= w; cost += (long long)in.W_exc * (excess(n, s) - o1);
        int df = sk[rl] - in.nskill[n]; if (df > 0) cost -= (long long)in.W_skill * df;
        if (--nc[n] == 0) cost -= in.W_cont;
      }
    }
    day[p] = -1; room[p] = -1; ot[p] = -1;
  }
  void setNurse(int r, int s, int n2) {
    int idx = r * S3 + s, n1 = rsn[idx];
    if (n1 == n2) return;
    int w = rw[idx];
    if (n1 >= 0) { int o = excess(n1, s); load[n1 * S3 + s] -= w; cost += (long long)in.W_exc * (excess(n1, s) - o); }
    { int o = excess(n2, s); load[n2 * S3 + s] += w; cost += (long long)in.W_exc * (excess(n2, s) - o); }
    int d = s / SH;
    int sk1 = n1 >= 0 ? in.nskill[n1] : 0, sk2 = in.nskill[n2];
    for (int q : rdList[r * D + d]) {
      int rl = s - day[q] * SH;
      int req = in.sk[q][rl];
      cost += (long long)in.W_skill * (max(0, req - sk2) - max(0, req - sk1));
      int* nc = &ncnt[(size_t)q * N];
      if (n1 >= 0) { if (--nc[n1] == 0) cost -= in.W_cont; }
      if (nc[n2]++ == 0) cost += in.W_cont;
    }
    rsn[idx] = n2;
  }
  bool roomOk(int p, int d, int r) {
    if (r < 0 || in.incompat[p][r]) return false;
    int e = min(D, d + in.los[p]), g = in.gender[p], c = in.cap[r];
    for (int d2 = d; d2 < e; d2++) {
      int rd = r * D + d2;
      if (roomCnt[rd] >= c || gCnt[rd * 2 + 1 - g] > 0) return false;
    }
    return true;
  }
  bool surgOk(int p, int d) { return sLoad[in.surg[p] * D + d] + in.dur[p] <= in.surgMax[in.surg[p]][d]; }
  bool otOk(int p, int d, int t) { return otLoad[t * D + d] + in.dur[p] <= in.otAvail[t][d]; }
  int pickOT(int p, int d) {
    // returns feasible OT or -1
    if (rnd(3) == 0) {
      int st = rnd(T);
      for (int i = 0; i < T; i++) { int t = (st + i) % T; if (otOk(p, d, t)) return t; }
      return -1;
    }
    int best = -1, bc = INT_MAX, cnt = 0; int ud = in.surg[p] * D + d;
    for (int t = 0; t < T; t++) {
      if (!otOk(p, d, t)) continue;
      int c = (otCnt[t * D + d] == 0 ? in.W_open : 0) + (sot[ud * T + t] == 0 && sDist[ud] > 0 ? in.W_tr : 0);
      if (c < bc) { bc = c; best = t; cnt = 1; }
      else if (c == bc && rnd(++cnt) == 0) best = t;
    }
    return best;
  }
  Sol snapshot() { Sol s; s.day = day; s.room = room; s.ot = ot; s.rsn = rsn; s.cost = cost; return s; }
  void load_sol(const Sol& s) {
    for (int p = 0; p < P; p++) if (day[p] >= 0) remPerson(p);
    for (int r = 0; r < R; r++) for (int sh = 0; sh < S3; sh++) if (s.rsn[r * S3 + sh] >= 0) setNurse(r, sh, s.rsn[r * S3 + sh]);
    for (int p = 0; p < P; p++) if (s.day[p] >= 0) addPerson(p, s.day[p], s.room[p], s.ot[p]);
  }

  void greedy() {
    vector<int> order(P);
    iota(order.begin(), order.end(), 0);
    shuffle(order.begin(), order.end(), rng);
    stable_sort(order.begin(), order.end(), [&](int a, int b) {
      if (in.mand[a] != in.mand[b]) return in.mand[a] > in.mand[b];
      if (in.mand[a]) return in.last[a] < in.last[b];
      return false; });
    for (int p : order) {
      long long bestc = LLONG_MAX; int bd = -1, br = -1, bt = -1;
      for (int d = in.rel[p]; d <= in.last[p]; d++) {
        if (!surgOk(p, d)) continue;
        int t = pickOT(p, d); if (t < 0) continue;
        for (int r : in.compatRooms[p]) {
          if (!roomOk(p, d, r)) continue;
          long long c0 = cost; addPerson(p, d, r, t); long long c = cost - c0; remPerson(p);
          if (c < bestc) { bestc = c; bd = d; br = r; bt = t; }
        }
      }
      if (bd >= 0 && bestc < 0) addPerson(p, bd, br, bt);
    }
  }
};

atomic<bool> stopFlag{false};
chrono::steady_clock::time_point T0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

struct Result { Sol best; long long iters = 0; };
#include <barrier>
mutex gmu; Sol gbest; bool ghas = false;
std::barrier<>* gbar = nullptr;
const int NSYNC = 5;

void runSA(int tid, uint64_t seed, double tlim, double tbeg, Result& res) {
  State st; st.init(seed);
  st.greedy();
  Sol best = st.snapshot();
  const int P = st.P, D = st.D, S3 = st.S3, SH = st.SH;
  double Tstart = getenv("TS") ? atof(getenv("TS")) : 500.0, Tend = getenv("TE") ? atof(getenv("TE")) : 0.2;
  double temp = Tstart;
  long long it = 0; int syncDone = 0;
  vector<int> ops, tmp; vector<array<int,5>> logv;
  const int pDaySwap = getenv("PD")?atoi(getenv("PD")):20, pEject = getenv("PE")?atoi(getenv("PE")):20, pEject2 = getenv("PE2")?atoi(getenv("PE2")):25, pRoomSwap = 8;
  auto accept = [&](long long delta) -> bool {
    if (delta <= 0) return true;
    return st.urand() < exp(-(double)delta / temp);
  };
  while (true) {
    if ((it & 1023) == 0) {
      double now = elapsed();
      if (now >= tlim && syncDone >= NSYNC) break;
      double frac = (now - tbeg) / max(1e-9, tlim - tbeg);
      temp = Tstart * pow(Tend / Tstart, frac);
      if (syncDone < NSYNC && (frac >= (syncDone + 1.0) / (NSYNC + 1) || now >= tlim)) {
        syncDone++;
        { lock_guard<mutex> lk(gmu); if (!ghas || best.cost < gbest.cost) { gbest = best; ghas = true; } }
        gbar->arrive_and_wait();
        Sol g; { lock_guard<mutex> lk(gmu); g = gbest; }
        if (g.cost < best.cost && (tid % 2 == 0 || syncDone == NSYNC)) { st.load_sol(g); best = st.snapshot(); }
        gbar->arrive_and_wait();
      }
    }
    it++;
    long long c0 = st.cost;
    int mv = st.rnd(100 + pDaySwap + pEject + pEject2 + pRoomSwap);
    if (mv < 42) {
      // nurse change on occupied room-shift
      int r = st.rnd(st.R), s = st.rnd(S3);
      if (st.roomCnt[r * D + s / SH] == 0) continue;
      auto& wn = in.workN[s]; if (wn.size() < 2) continue;
      int n1 = st.rsn[r * S3 + s];
      int n2;
      if (st.rnd(2) == 0) {
        // pick nurse from adjacent shift in same room (continuity)
        int s2 = s + (st.rnd(2) ? 1 : -1);
        if (s2 < 0 || s2 >= S3) continue;
        n2 = st.rsn[r * S3 + s2];
        if (n2 < 0 || in.nmax[n2][s] < 0) continue;
      } else n2 = wn[st.rnd(wn.size())];
      if (n2 == n1) continue;
      st.setNurse(r, s, n2);
      if (!accept(st.cost - c0)) st.setNurse(r, s, n1);
    } else if (mv < 48) {
      // nurse swap between two rooms in same shift
      int s = st.rnd(S3); int r1 = st.rnd(st.R), r2 = st.rnd(st.R);
      if (r1 == r2) continue;
      int d = s / SH;
      if (st.roomCnt[r1 * D + d] == 0 && st.roomCnt[r2 * D + d] == 0) continue;
      int n1 = st.rsn[r1 * S3 + s], n2 = st.rsn[r2 * S3 + s];
      if (n1 == n2) continue;
      st.setNurse(r1, s, n2); st.setNurse(r2, s, n1);
      if (!accept(st.cost - c0)) { st.setNurse(r1, s, n1); st.setNurse(r2, s, n2); }
    } else if (mv < 56) {
      // block nurse move: assign nurse n to room r for consecutive days in the same shift type
      int r = st.rnd(st.R), s = st.rnd(S3);
      int d = s / SH, k = s % SH;
      if (st.roomCnt[r * D + d] == 0) continue;
      auto& wn = in.workN[s]; if (wn.empty()) continue;
      int n = wn[st.rnd(wn.size())];
      if (st.rnd(2) == 0) {
        int s2 = s + (st.rnd(2) ? SH : -SH);
        if (s2 >= 0 && s2 < S3) { int n2 = st.rsn[r * S3 + s2]; if (n2 >= 0 && in.nmax[n2][s] >= 0) n = n2; }
      }
      int len = 1 + st.rnd(7);
      vector<array<int,5>>& log = logv; log.clear();
      for (int d2 = d; d2 < D && d2 < d + len; d2++) {
        int s2 = d2 * SH + k;
        if (in.nmax[n][s2] < 0 || st.roomCnt[r * D + d2] == 0) break;
        int o = st.rsn[r * S3 + s2];
        if (o != n) { log.push_back({r, s2, o, 0, 0}); st.setNurse(r, s2, n); }
      }
      if (log.empty()) continue;
      if (!accept(st.cost - c0)) for (int i = (int)log.size() - 1; i >= 0; i--) st.setNurse(log[i][0], log[i][1], log[i][2]);
    } else if (mv < 60) {
      // insert unscheduled patient
      int p = st.rnd(P); if (st.day[p] >= 0) continue;
      int d = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
      if (!st.surgOk(p, d)) continue;
      auto& cr = in.compatRooms[p]; if (cr.empty()) continue;
      int r = (cr.empty() ? -1 : cr[st.rnd(cr.size())]);
      if (!st.roomOk(p, d, r)) continue;
      int t = st.pickOT(p, d); if (t < 0) continue;
      st.addPerson(p, d, r, t);
      if (!accept(st.cost - c0)) st.remPerson(p);
    } else if (mv < 64) {
      // remove optional
      int p = st.rnd(P); if (st.day[p] < 0 || in.mand[p]) continue;
      int d = st.day[p], r = st.room[p], t = st.ot[p];
      st.remPerson(p);
      if (!accept(st.cost - c0)) st.addPerson(p, d, r, t);
    } else if (mv < 70) {
      // replace: remove scheduled optional q, insert unscheduled p
      int q = st.rnd(P); if (st.day[q] < 0 || in.mand[q]) continue;
      int p = st.rnd(P); if (st.day[p] >= 0) continue;
      int qd = st.day[q], qr = st.room[q], qt = st.ot[q];
      st.remPerson(q);
      int d, r;
      if (st.rnd(2) == 0 && qd >= in.rel[p] && qd <= in.last[p]) { d = qd; } else d = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
      auto& cr = in.compatRooms[p];
      if (st.rnd(2) == 0 && !in.incompat[p][qr]) r = qr; else r = cr.empty() ? -1 : (cr.empty() ? -1 : cr[st.rnd(cr.size())]);
      int t = -1;
      if (r >= 0 && st.surgOk(p, d) && st.roomOk(p, d, r)) t = st.pickOT(p, d);
      if (t < 0) { st.addPerson(q, qd, qr, qt); continue; }
      st.addPerson(p, d, r, t);
      if (!accept(st.cost - c0)) { st.remPerson(p); st.addPerson(q, qd, qr, qt); }
    } else if (mv < 100) {
      // move scheduled patient
      int p = st.rnd(P); if (st.day[p] < 0) continue;
      int od = st.day[p], orr = st.room[p], ot = st.ot[p];
      int kind = st.rnd(4);
      int d = od, r = orr, t = ot;
      st.remPerson(p);
      if (kind == 0) { // change room
        auto& cr = in.compatRooms[p]; r = (cr.empty() ? -1 : cr[st.rnd(cr.size())]);
      } else if (kind == 1) { // change OT
        t = st.rnd(st.T);
      } else if (kind == 2) { // shift day by small amount
        d = od + (st.rnd(2) ? 1 : -1) * (1 + st.rnd(2));
        t = -2;
      } else { // all random
        d = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
        auto& cr = in.compatRooms[p]; r = (cr.empty() ? -1 : cr[st.rnd(cr.size())]); t = -2;
      }
      bool ok = d >= in.rel[p] && d <= in.last[p] && (d == od || st.surgOk(p, d)) && st.roomOk(p, d, r);
      if (ok && d == od && t == ot) ok = (r != orr);
      if (ok) { if (t == -2) t = st.pickOT(p, d); if (t < 0 || !st.otOk(p, d, t)) ok = false; }
      if (ok && d == od && t == ot && r == orr) ok = false;
      if (!ok) { st.addPerson(p, od, orr, ot); continue; }
      st.addPerson(p, d, r, t);
      if (!accept(st.cost - c0)) { st.remPerson(p); st.addPerson(p, od, orr, ot); }
    } else if (mv < 100 + pDaySwap) {
      // swap days of two scheduled patients of same surgeon
      int p = st.rnd(P); if (st.day[p] < 0) continue;
      auto& sp = in.surgPat[in.surg[p]];
      int q = sp[st.rnd(sp.size())];
      if (q == p || st.day[q] < 0 || st.day[q] == st.day[p]) continue;
      int pd = st.day[p], pr = st.room[p], pt = st.ot[p], qd = st.day[q], qr = st.room[q], qt = st.ot[q];
      if (qd < in.rel[p] || qd > in.last[p] || pd < in.rel[q] || pd > in.last[q]) continue;
      st.remPerson(p); st.remPerson(q);
      ops.clear();
      bool ok = true;
      for (int k = 0; k < 2 && ok; k++) {
        int x = k ? q : p, d = k ? pd : qd;
        int r = k ? qr : pr;
        if (st.rnd(3) == 0) r = k ? pr : qr;
        if (st.rnd(4) == 0) { auto& cr = in.compatRooms[x]; r = (cr.empty() ? -1 : cr[st.rnd(cr.size())]); }
        if (!st.surgOk(x, d) || !st.roomOk(x, d, r)) { ok = false; break; }
        int t = st.pickOT(x, d); if (t < 0) { ok = false; break; }
        st.addPerson(x, d, r, t); ops.push_back(x);
      }
      if (ok && accept(st.cost - c0)) {}
      else { for (int x : ops) st.remPerson(x); st.addPerson(p, pd, pr, pt); st.addPerson(q, qd, qr, qt); }
    } else if (mv < 100 + pDaySwap + pEject) {
      // insert unscheduled p at day d ejecting patients of same surgeon on that day, then refill
      int p = st.rnd(P); if (st.day[p] >= 0) continue;
      int u = in.surg[p];
      int d = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
      if (in.surgMax[u][d] < in.dur[p]) continue;
      vector<int>& cand = tmp; cand.clear();
      for (int q : in.surgPat[u]) if (st.day[q] == d && !in.mand[q]) cand.push_back(q);
      // undo log
      vector<array<int,5>>& log = logv; log.clear();
      auto doRem = [&](int x) { log.push_back({0, x, st.day[x], st.room[x], st.ot[x]}); st.remPerson(x); };
      auto doAdd = [&](int x, int dd, int r, int t) { log.push_back({1, x, dd, r, t}); st.addPerson(x, dd, r, t); };
      shuffle(cand.begin(), cand.end(), st.rng);
      int ci = 0;
      while (!st.surgOk(p, d) && ci < (int)cand.size()) doRem(cand[ci++]);
      bool ok = st.surgOk(p, d);
      if (ok) {
        int r = -1;
        if (ci > 0 && st.rnd(2) == 0 && !in.incompat[p][log[0][3]]) r = log[0][3];
        if (r < 0 || !st.roomOk(p, d, r)) { auto& cr = in.compatRooms[p]; r = (cr.empty() ? -1 : cr[st.rnd(cr.size())]); }
        if (!st.roomOk(p, d, r)) ok = false;
        else {
          int t = st.pickOT(p, d);
          if (t < 0) ok = false; else doAdd(p, d, r, t);
        }
      }
      if (ok) {
        // try to refill with other unscheduled patients of surgeon u on day d
        for (int tries = 0; tries < 6; tries++) {
          int x = in.surgPat[u][st.rnd(in.surgPat[u].size())];
          if (st.day[x] >= 0 || d < in.rel[x] || d > in.last[x] || !st.surgOk(x, d)) continue;
          auto& cr = in.compatRooms[x]; int r = (cr.empty() ? -1 : cr[st.rnd(cr.size())]);
          if (!st.roomOk(x, d, r)) continue;
          int t = st.pickOT(x, d); if (t < 0) continue;
          doAdd(x, d, r, t);
        }
      }
      if (!(ok && accept(st.cost - c0))) {
        for (int i = (int)log.size() - 1; i >= 0; i--) {
          auto& L = log[i];
          if (L[0] == 1) st.remPerson(L[1]); else st.addPerson(L[1], L[2], L[3], L[4]);
        }
      }
    } else if (mv < 100 + pDaySwap + pEject + pEject2) {
      // general ejection: place p (scheduled or not) at (d,r), ejecting optional patients blocking surgeon/room, then reinsert ejected
      int p = st.rnd(P);
      int u = in.surg[p];
      int d = in.rel[p] + st.rnd(in.last[p] - in.rel[p] + 1);
      if (in.surgMax[u][d] < in.dur[p]) continue;
      auto& cr = in.compatRooms[p]; int r = (cr.empty() ? -1 : cr[st.rnd(cr.size())]);
      if (st.day[p] == d && st.room[p] == r) continue;
      vector<array<int,5>>& log = logv; log.clear();
      auto doRem = [&](int x) { log.push_back({0, x, st.day[x], st.room[x], st.ot[x]}); st.remPerson(x); };
      auto doAdd = [&](int x, int dd, int rr, int t) { log.push_back({1, x, dd, rr, t}); st.addPerson(x, dd, rr, t); };
      vector<int>& ej = tmp; ej.clear();
      if (st.day[p] >= 0) doRem(p);
      bool ok = true;
      // surgeon
      if (!st.surgOk(p, d)) {
        vector<int>& cand = ops; cand.clear();
        for (int q : in.surgPat[u]) if (st.day[q] == d && !in.mand[q]) cand.push_back(q);
        shuffle(cand.begin(), cand.end(), st.rng);
        for (int q : cand) { if (st.surgOk(p, d)) break; doRem(q); ej.push_back(q); }
        ok = st.surgOk(p, d);
      }
      if (ok && !st.roomOk(p, d, r)) {
        int e = min(D, d + in.los[p]), g = in.gender[p];
        for (int d2 = d; d2 < e && ok; d2++) {
          int rd = r * D + d2;
          while (st.roomCnt[rd] >= in.cap[r] || st.gCnt[rd * 2 + 1 - g] > 0) {
            // pick an ejectable patient in this room-day (prefer opposite gender)
            int pick = -1, cnt = 0;
            bool needG = st.gCnt[rd * 2 + 1 - g] > 0;
            for (int q : st.rdList[rd]) {
              if (q >= P || in.mand[q]) continue;
              if (needG && in.gender[q] == g) continue;
              if (st.rnd(++cnt) == 0) pick = q;
            }
            if (pick < 0) { ok = false; break; }
            doRem(pick); ej.push_back(pick);
          }
        }
        if (ok && ej.size() > 3) ok = false;
      }
      if (ok) {
        int t = st.pickOT(p, d);
        if (t < 0) ok = false; else doAdd(p, d, r, t);
      }
      if (ok) {
        for (int x : ej) {
          for (int tries = 0; tries < 4; tries++) {
            int dd = in.rel[x] + st.rnd(in.last[x] - in.rel[x] + 1);
            if (!st.surgOk(x, dd)) continue;
            auto& cx = in.compatRooms[x]; int rr = (cx.empty() ? -1 : cx[st.rnd(cx.size())]);
            if (!st.roomOk(x, dd, rr)) continue;
            int t = st.pickOT(x, dd); if (t < 0) continue;
            doAdd(x, dd, rr, t); break;
          }
        }
      }
      if (!(ok && accept(st.cost - c0))) {
        for (int i = (int)log.size() - 1; i >= 0; i--) {
          auto& L = log[i];
          if (L[0] == 1) st.remPerson(L[1]); else st.addPerson(L[1], L[2], L[3], L[4]);
        }
      }
    } else {
      // swap rooms of two scheduled patients
      int p = st.rnd(P), q = st.rnd(P);
      if (p == q || st.day[p] < 0 || st.day[q] < 0 || st.room[p] == st.room[q]) continue;
      int pd = st.day[p], pr = st.room[p], pt = st.ot[p], qd = st.day[q], qr = st.room[q], qt = st.ot[q];
      if (in.incompat[p][qr] || in.incompat[q][pr]) continue;
      st.remPerson(p); st.remPerson(q);
      bool ok = st.roomOk(p, pd, qr);
      if (ok) { st.addPerson(p, pd, qr, pt); ok = st.roomOk(q, qd, pr); if (!ok) st.remPerson(p); }
      if (!ok) { st.addPerson(p, pd, pr, pt); st.addPerson(q, qd, qr, qt); continue; }
      st.addPerson(q, qd, pr, qt);
      if (!accept(st.cost - c0)) { st.remPerson(p); st.remPerson(q); st.addPerson(p, pd, pr, pt); st.addPerson(q, qd, qr, qt); }
    }
    if (st.cost < best.cost) best = st.snapshot();
  }
  res.best = best; res.iters = it;
}

void writeSol(const Sol& s, const string& f) {
  json j; j["patients"] = json::array(); j["nurses"] = json::array();
  for (int p = 0; p < in.P; p++) {
    json x; x["id"] = in.pid[p];
    if (s.day[p] < 0) x["admission_day"] = "none";
    else { x["admission_day"] = s.day[p]; x["room"] = in.rid[s.room[p]]; x["operating_theater"] = in.tid[s.ot[p]]; }
    j["patients"].push_back(x);
  }
  for (int n = 0; n < in.N; n++) {
    json x; x["id"] = in.nid[n]; x["assignments"] = json::array();
    for (int sh = 0; sh < in.S3; sh++) {
      if (in.nmax[n][sh] < 0) continue;
      json a; a["day"] = sh / in.SH; a["shift"] = in.shiftNames[sh % in.SH]; a["rooms"] = json::array();
      for (int r = 0; r < in.R; r++) if (s.rsn[r * in.S3 + sh] == n) a["rooms"].push_back(in.rid[r]);
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  ofstream os(f); os << j.dump(1) << endl;
}

int main(int argc, char** argv) {
  T0 = chrono::steady_clock::now();
  if (argc < 5) { cerr << "usage: ihtp instance solution time_limit seed\n"; return 1; }
  string inst = argv[1], out = argv[2];
  double tl = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  readInput(inst);
  double tlim = max(0.5, tl * 0.97 - 1.0);
  int NT = 4;
  vector<Result> res(NT);
  gbar = new std::barrier<>(NT);
  vector<thread> th;
  for (int i = 0; i < NT; i++) th.emplace_back(runSA, i, seed * 1000003ULL + i * 7919ULL + 1, tlim, elapsed(), ref(res[i]));
  for (auto& t : th) t.join();
  int bi = 0;
  for (int i = 0; i < NT; i++) { cerr << "thread " << i << " cost " << res[i].best.cost << " iters " << res[i].iters << "\n"; if (res[i].best.cost < res[bi].best.cost) bi = i; }
  writeSol(res[bi].best, out);
  cerr << "best " << res[bi].best.cost << " time " << elapsed() << "\n";
  return 0;
}
