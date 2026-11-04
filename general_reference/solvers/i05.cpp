#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

// ---------------- Instance ----------------
int D, SH, NS, R, T, U, N, P, O, NG, NST;
ll W[8];
const ll HW = 5000;
ll HWT = 5000;
vector<string> shiftNames, ageNames;
vector<string> rid, tid, uid, nid, sid;
vector<int> cap;
vector<vector<int>> otAvail, surgMax; // [t][d], [u][d]
struct Stay {
  int gender, age, los, release, last, dur, surgeon, mand, occ, fixedRoom;
  vector<int> wl, sk;
  vector<char> incompat;
  vector<int> compatRooms;
};
vector<Stay> st;
vector<int> nskill;
vector<vector<int>> nmax; // [n][s] -1 not working
vector<vector<int>> nursesIn; // per shift

void readInstance(const string &f) {
  ifstream is(f); json j; is >> j;
  D = j["days"]; NG = j["age_groups"].size(); SH = j["shift_types"].size(); NS = D * SH;
  for (auto &x : j["shift_types"]) shiftNames.push_back(x);
  for (auto &x : j["age_groups"]) ageNames.push_back(x);
  auto &w = j["weights"];
  W[0] = w["room_mixed_age"]; W[1] = w["room_nurse_skill"]; W[2] = w["continuity_of_care"]; W[3] = w["nurse_eccessive_workload"];
  W[4] = w["open_operating_theater"]; W[5] = w["surgeon_transfer"]; W[6] = w["patient_delay"]; W[7] = w["unscheduled_optional"];
  map<string,int> rmap, tmap, umap, amap;
  for (int g = 0; g < NG; g++) amap[ageNames[g]] = g;
  for (auto &x : j["rooms"]) { rmap[x["id"]] = rid.size(); rid.push_back(x["id"]); cap.push_back(x["capacity"]); }
  R = rid.size();
  for (auto &x : j["operating_theaters"]) { tmap[x["id"]] = tid.size(); tid.push_back(x["id"]); otAvail.push_back(x["availability"].get<vector<int>>()); }
  T = tid.size();
  for (auto &x : j["surgeons"]) { umap[x["id"]] = uid.size(); uid.push_back(x["id"]); surgMax.push_back(x["max_surgery_time"].get<vector<int>>()); }
  U = uid.size();
  P = j["patients"].size(); O = j["occupants"].size(); NST = P + O;
  st.resize(NST);
  for (int i = 0; i < P; i++) {
    auto &x = j["patients"][i]; Stay &s = st[i];
    sid.push_back(x["id"]);
    s.gender = (x["gender"] == "A") ? 0 : 1; s.age = amap[x["age_group"]]; s.los = x["length_of_stay"];
    s.release = x["surgery_release_day"]; s.mand = x["mandatory"]; s.last = s.mand ? (int)x["surgery_due_day"] : D - 1;
    if (s.last > D - 1) s.last = D - 1;
    s.dur = x["surgery_duration"]; s.surgeon = umap[x["surgeon_id"]]; s.occ = 0; s.fixedRoom = -1;
    s.incompat.assign(R, 0);
    if (!x["incompatible_room_ids"].is_null()) for (auto &y : x["incompatible_room_ids"]) s.incompat[rmap[y]] = 1;
    for (int r = 0; r < R; r++) if (!s.incompat[r]) s.compatRooms.push_back(r);
    s.wl = x["workload_produced"].get<vector<int>>(); s.sk = x["skill_level_required"].get<vector<int>>();
  }
  for (int i = 0; i < O; i++) {
    auto &x = j["occupants"][i]; Stay &s = st[P + i];
    sid.push_back(x["id"]);
    s.gender = (x["gender"] == "A") ? 0 : 1; s.age = amap[x["age_group"]]; s.los = x["length_of_stay"];
    s.release = 0; s.last = 0; s.mand = 1; s.dur = 0; s.surgeon = -1; s.occ = 1; s.fixedRoom = rmap[x["room_id"]];
    s.incompat.assign(R, 0);
    s.wl = x["workload_produced"].get<vector<int>>(); s.sk = x["skill_level_required"].get<vector<int>>();
  }
  N = j["nurses"].size();
  nmax.assign(N, vector<int>(NS, -1)); nursesIn.assign(NS, {});
  map<string,int> smap; for (int k = 0; k < SH; k++) smap[shiftNames[k]] = k;
  for (int n = 0; n < N; n++) {
    auto &x = j["nurses"][n]; nid.push_back(x["id"]); nskill.push_back(x["skill_level"]);
    for (auto &y : x["working_shifts"]) { int s = (int)y["day"] * SH + smap[y["shift"]]; nmax[n][s] = y["max_load"]; }
  }
  for (int s = 0; s < NS; s++) for (int n = 0; n < N; n++) if (nmax[n][s] >= 0) nursesIn[s].push_back(n);
}

// ---------------- State ----------------
struct Solution { vector<int> day, room, ot, nurse; ll cost; };

struct State {
  vector<int> day, room, ot;
  vector<int> cnt, cA, cB, ageC; // room-day
  vector<vector<int>> lst;       // room-day stays
  vector<int> nurse;             // r*NS+s
  vector<int> load;              // n*NS+s
  vector<int> ncnt, distinct;    // stay*N+n
  vector<int> otLoad, otCnt, surgLoad, surgOt, surgNum;
  ll cost = 0; int hard = 0; // hard measured in units
  mt19937_64 rng;

  void init(uint64_t seed) {
    rng.seed(seed);
    day.assign(NST, -1); room.assign(NST, -1); ot.assign(NST, -1);
    cnt.assign(R * D, 0); cA = cnt; cB = cnt; ageC.assign(R * D * NG, 0); lst.assign(R * D, {});
    nurse.assign(R * NS, -1); load.assign(N * NS, 0);
    ncnt.assign((size_t)NST * N, 0); distinct.assign(NST, 0);
    otLoad.assign(T * D, 0); otCnt = otLoad; surgLoad.assign(U * D, 0); surgOt.assign(U * D * T, 0); surgNum.assign(U * D, 0);
    cost = 0;
    for (int i = 0; i < P; i++) cost += st[i].mand ? HW : W[7];
    for (int r = 0; r < R; r++) for (int s = 0; s < NS; s++) {
      if (!nursesIn[s].empty()) nurse[r * NS + s] = nursesIn[s][rng() % nursesIn[s].size()];
    }
    for (int i = P; i < NST; i++) insertStay(i, 0, st[i].fixedRoom, -1);
  }
  inline ll rdCost(int k) const {
    ll c = 0; int r = k / D;
    if (cnt[k] > cap[r]) c += HW * (cnt[k] - cap[r]);
    c += HW * min(cA[k], cB[k]);
    if (cnt[k] > 1) {
      int mn = -1, mx = -1;
      for (int g = 0; g < NG; g++) if (ageC[k * NG + g]) { if (mn < 0) mn = g; mx = g; }
      c += W[0] * (mx - mn);
    }
    return c;
  }
  inline ll excess(int n, int s) const { int e = load[n * NS + s] - nmax[n][s]; return e > 0 ? W[3] * e : 0; }
  inline ll skillPen(int req, int n) const { int e = req - (n < 0 ? 0 : nskill[n]); return e > 0 ? W[1] * e : 0; }
  inline ll otCost(int t, int d) const {
    int k = t * D + d; ll c = 0;
    if (otCnt[k] > 0) c += W[4];
    if (otLoad[k] > otAvail[t][d]) c += HWT * (otLoad[k] - otAvail[t][d]);
    return c;
  }
  inline ll surgCost(int u, int d) const {
    int k = u * D + d; ll c = 0;
    if (surgLoad[k] > surgMax[u][d]) c += HWT * (surgLoad[k] - surgMax[u][d]);
    if (surgNum[k] > 1) c += W[5] * (surgNum[k] - 1);
    return c;
  }
  // sign = +1 insert, -1 remove
  ll applyStay(int i, int d, int r, int t, int sg) {
    const Stay &S = st[i]; ll c = 0;
    int end = min(D, d + S.los);
    for (int dd = d; dd < end; dd++) {
      int k = r * D + dd;
      c -= rdCost(k);
      cnt[k] += sg; (S.gender == 0 ? cA[k] : cB[k]) += sg; ageC[k * NG + S.age] += sg;
      if (sg > 0) lst[k].push_back(i);
      else { auto &L = lst[k]; for (size_t q = 0; q < L.size(); q++) if (L[q] == i) { L[q] = L.back(); L.pop_back(); break; } }
      c += rdCost(k);
      for (int sh = 0; sh < SH; sh++) {
        int s = dd * SH + sh, rel = (dd - d) * SH + sh;
        int n = nurse[r * NS + s];
        if (n < 0) { c += sg * HW; continue; }
        c += sg * skillPen(S.sk[rel], n);
        c -= excess(n, s); load[n * NS + s] += sg * S.wl[rel]; c += excess(n, s);
        int &nc = ncnt[(size_t)i * N + n];
        if (sg > 0) { if (nc++ == 0) { distinct[i]++; c += W[2]; } }
        else { if (--nc == 0) { distinct[i]--; c -= W[2]; } }
      }
    }
    if (!S.occ) {
      int k = t * D + d;
      c -= otCost(t, d); otLoad[k] += sg * S.dur; otCnt[k] += sg; c += otCost(t, d);
      int u = S.surgeon, ku = u * D + d;
      c -= surgCost(u, d);
      surgLoad[ku] += sg * S.dur;
      int &so = surgOt[ku * T + t];
      if (sg > 0) { if (so++ == 0) surgNum[ku]++; } else { if (--so == 0) surgNum[ku]--; }
      c += surgCost(u, d);
      c += sg * W[6] * (d - S.release);
      c -= sg * (S.mand ? HW : W[7]);
    }
    if (sg > 0) { day[i] = d; room[i] = r; ot[i] = t; } else { day[i] = -1; room[i] = -1; ot[i] = -1; }
    cost += c; return c;
  }
  ll insertStay(int i, int d, int r, int t) { return applyStay(i, d, r, t, 1); }
  ll removeStay(int i) { return applyStay(i, day[i], room[i], ot[i], -1); }
  ll setNurse(int r, int s, int nn) {
    int on = nurse[r * NS + s]; if (on == nn) return 0;
    ll c = 0; int d = s / SH;
    auto &L = lst[r * D + d];
    int wsum = 0;
    for (int i : L) {
      const Stay &S = st[i]; int rel = s - day[i] * SH; int req = S.sk[rel];
      wsum += S.wl[rel];
      if (on >= 0) {
        c -= skillPen(req, on);
        int &nc = ncnt[(size_t)i * N + on]; if (--nc == 0) { distinct[i]--; c -= W[2]; }
      } else c -= HW;
      c += skillPen(req, nn);
      int &nc2 = ncnt[(size_t)i * N + nn]; if (nc2++ == 0) { distinct[i]++; c += W[2]; }
    }
    if (wsum) {
      if (on >= 0) { c -= excess(on, s); load[on * NS + s] -= wsum; c += excess(on, s); }
      c -= excess(nn, s); load[nn * NS + s] += wsum; c += excess(nn, s);
    }
    nurse[r * NS + s] = nn;
    cost += c; return c;
  }
  bool feasible() const {
    for (int k = 0; k < T * D; k++) if (otLoad[k] > otAvail[k / D][k % D]) return false;
    for (int k = 0; k < U * D; k++) if (surgLoad[k] > surgMax[k / D][k % D]) return false;
    for (int k = 0; k < R * D; k++) if (cnt[k] > cap[k / D] || (cA[k] && cB[k])) return false;
    for (int i = 0; i < P; i++) if (st[i].mand && day[i] < 0) return false;
    return true;
  }
  Solution snapshot() const { return Solution{day, room, ot, nurse, cost}; }
};

// ---------------- Solver ----------------
double timeLimit; chrono::steady_clock::time_point t0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - t0).count(); }

struct Op { int type; int i, d, r, t; }; // type 0: stay was inserted at (d,r,t) -> undo remove; 1: stay removed from (d,r,t) -> undo insert; 2: nurse r,s(d) old n(t)

void greedyInit(State &S) {
  vector<int> order;
  for (int i = 0; i < P; i++) order.push_back(i);
  sort(order.begin(), order.end(), [&](int a, int b) {
    if (st[a].mand != st[b].mand) return st[a].mand > st[b].mand;
    return st[a].last - st[a].release < st[b].last - st[b].release; });
  for (int i : order) {
    ll best = LLONG_MAX; int bd = -1, br = -1, bt = -1;
    for (int d = st[i].release; d <= st[i].last; d++) for (int r : st[i].compatRooms) for (int t = 0; t < T; t++) {
      ll c = S.insertStay(i, d, r, t); S.removeStay(i);
      if (c < best) { best = c; bd = d; br = r; bt = t; }
    }
    if (bd >= 0 && (best < 0)) S.insertStay(i, bd, br, bt);
  }
}

Solution runSA(uint64_t seed, double tl, const Solution *startSol, double T0) {
  State S; S.init(seed);
  if (startSol) {
    for (int i = 0; i < P; i++) if (startSol->day[i] >= 0) S.insertStay(i, startSol->day[i], startSol->room[i], startSol->ot[i]);
    for (int r = 0; r < R; r++) for (int s = 0; s < NS; s++) if (startSol->nurse[r * NS + s] >= 0) S.setNurse(r, s, startSol->nurse[r * NS + s]);
  } else greedyInit(S);
  // greedy nurse: nothing for now
  Solution best; best.cost = LLONG_MAX;
  if (S.feasible()) best = S.snapshot();
  auto &rng = S.rng;
  auto rnd = [&](int n) { return (int)(rng() % (uint64_t)n); };
  auto rnd01 = [&]() { return (rng() >> 11) * (1.0 / 9007199254740992.0); };
  vector<Op> ops; ops.reserve(64);
  double T1 = getenv("T1") ? atof(getenv("T1")) : 0.3, temp = T0;
  double start = elapsed();
  long long it = 0;
  vector<int> scheduled;
  while (true) {
    if ((it & 255) == 0) {
      double e = elapsed(); if (e > tl) break;
      double f = (e - start) / (tl - start);
      temp = T0 * pow(T1 / T0, f);
    }
    it++;
    ops.clear(); ll delta = 0;
    int mv = rnd(100);
    auto doRemove = [&](int i) { ops.push_back({1, i, S.day[i], S.room[i], S.ot[i]}); delta += S.removeStay(i); };
    auto doInsert = [&](int i, int d, int r, int t) { ops.push_back({0, i, d, r, t}); delta += S.insertStay(i, d, r, t); };
    auto doNurse = [&](int r, int s, int n) { int on = S.nurse[r * NS + s]; if (on == n) return; ops.push_back({2, -1, s, r, on}); delta += S.setNurse(r, s, n); };
    auto slackDay = [&](int i) {
      const Stay &q = st[i]; int u = q.surgeon; int cntd = 0, pick = -1;
      for (int d = q.release; d <= q.last; d++) {
        int ld = S.surgLoad[u * D + d] - (S.day[i] == d ? q.dur : 0);
        if (d != S.day[i] && ld + q.dur <= surgMax[u][d]) { cntd++; if (rnd(cntd) == 0) pick = d; }
      }
      return pick;
    };
    if (mv < 35) {
      int i = rnd(P); const Stay &st_ = st[i];
      if (st_.compatRooms.empty()) continue;
      if (S.day[i] < 0) {
        int d = -1; if (rnd(2)) d = slackDay(i);
        if (d < 0) d = st_.release + rnd(st_.last - st_.release + 1);
        int t = rnd(T); { int u = st_.surgeon; for (int tt = 0; tt < T; tt++) if (S.surgOt[(u * D + d) * T + tt] > 0) { t = tt; break; } }
        doInsert(i, d, st_.compatRooms[rnd(st_.compatRooms.size())], t);
      } else {
        int d = S.day[i], r = S.room[i], t = S.ot[i];
        int k = rnd(10);
        if (!st_.mand && k == 0) { doRemove(i); }
        else {
          if (k <= 1) d = st_.release + rnd(st_.last - st_.release + 1);
          else if (k <= 3) { int dd = slackDay(i); if (dd < 0) continue; d = dd; }
          else if (k <= 6) r = st_.compatRooms[rnd(st_.compatRooms.size())];
          else if (k <= 8) t = rnd(T);
          else { d = st_.release + rnd(st_.last - st_.release + 1); r = st_.compatRooms[rnd(st_.compatRooms.size())]; t = rnd(T); }
          if (d != S.day[i] && rnd(2)) { int u = st_.surgeon; for (int tt = 0; tt < T; tt++) if (S.surgOt[(u * D + d) * T + tt] > 0) { t = tt; break; } }
          if (d == S.day[i] && r == S.room[i] && t == S.ot[i]) continue;
          doRemove(i); doInsert(i, d, r, t);
        }
      }
    } else if (mv < 40) {
      // replace: scheduled optional i out, unscheduled j in
      int i = rnd(P), j = rnd(P);
      if (i == j || S.day[i] < 0 || S.day[j] >= 0 || st[i].mand || st[j].compatRooms.empty()) continue;
      int d = S.day[i], r = S.room[i], t = S.ot[i];
      if (d < st[j].release || d > st[j].last || rnd(4) == 0) d = st[j].release + rnd(st[j].last - st[j].release + 1);
      if (st[j].incompat[r] || rnd(3) == 0) r = st[j].compatRooms[rnd(st[j].compatRooms.size())];
      { int u = st[j].surgeon; for (int tt = 0; tt < T; tt++) if (S.surgOt[(u * D + d) * T + tt] > 0) { t = tt; break; } }
      doRemove(i); doInsert(j, d, r, t);
    } else if (mv < 45) {
      // swap rooms of two patients / or replace optional
      int i = rnd(P), j = rnd(P);
      if (i == j || S.day[i] < 0 || S.day[j] < 0) continue;
      int ri = S.room[i], rj = S.room[j];
      if (ri == rj || st[i].incompat[rj] || st[j].incompat[ri]) continue;
      int di = S.day[i], ti = S.ot[i], dj = S.day[j], tj = S.ot[j];
      doRemove(i); doRemove(j); doInsert(i, di, rj, ti); doInsert(j, dj, ri, tj);
    } else if (mv < 50) {
      // swap days/ot of two patients of same surgeon? swap days generally
      int i = rnd(P), j = rnd(P);
      if (i == j || S.day[i] < 0 || S.day[j] < 0) continue;
      int di = S.day[i], dj = S.day[j];
      if (di == dj || dj < st[i].release || dj > st[i].last || di < st[j].release || di > st[j].last) continue;
      int ri = S.room[i], rj = S.room[j], ti = S.ot[i], tj = S.ot[j];
      doRemove(i); doRemove(j); doInsert(i, dj, ri, tj); doInsert(j, di, rj, ti);
    } else if (mv < 70) {
      int r = rnd(R), s = rnd(NS);
      if (nursesIn[s].empty()) continue;
      doNurse(r, s, nursesIn[s][rnd(nursesIn[s].size())]);
    } else if (mv < 88) {
      // chain: same nurse on same shift type consecutive days in room r
      int r = rnd(R), s = rnd(NS);
      if (nursesIn[s].empty()) continue;
      int n = (rnd(2) == 0) ? S.nurse[r * NS + s] : nursesIn[s][rnd(nursesIn[s].size())];
      if (n < 0) continue;
      int len = 1 + rnd(7);
      // extend backward random too
      int sb = s; int back = rnd(len);
      for (int q = 0; q < back && sb - SH >= 0 && nmax[n][sb - SH] >= 0; q++) sb -= SH;
      for (int q = 0, ss = sb; q < len && ss < NS && nmax[n][ss] >= 0; q++, ss += SH) doNurse(r, ss, n);
      if (ops.empty()) continue;
    } else {
      int s = rnd(NS), r1 = rnd(R), r2 = rnd(R);
      if (r1 == r2) continue;
      int n1 = S.nurse[r1 * NS + s], n2 = S.nurse[r2 * NS + s];
      if (n1 == n2 || n1 < 0 || n2 < 0) continue;
      doNurse(r1, s, n2); doNurse(r2, s, n1);
    }
    if (delta <= 0 || rnd01() < exp(-delta / temp)) {
      if (S.cost < best.cost && S.feasible()) best = S.snapshot();
    } else {
      for (int q = (int)ops.size() - 1; q >= 0; q--) {
        Op &o = ops[q];
        if (o.type == 0) S.removeStay(o.i);
        else if (o.type == 1) S.insertStay(o.i, o.d, o.r, o.t);
        else S.setNurse(o.r, o.d, o.t);
      }
    }
  }
  if (best.cost == LLONG_MAX) best = S.snapshot();
  if (getenv("VERB")) fprintf(stderr, "seed %llu iters %lld best %lld cur %lld\n", (unsigned long long)seed, it, best.cost, S.cost);
  return best;
}

void writeSolution(const Solution &sol, const string &f) {
  json j; j["patients"] = json::array();
  for (int i = 0; i < P; i++) {
    json p; p["id"] = sid[i];
    if (sol.day[i] < 0) p["admission_day"] = "none";
    else { p["admission_day"] = sol.day[i]; p["room"] = rid[sol.room[i]]; p["operating_theater"] = tid[sol.ot[i]]; }
    j["patients"].push_back(p);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < N; n++) {
    json jn; jn["id"] = nid[n]; jn["assignments"] = json::array();
    for (int s = 0; s < NS; s++) if (nmax[n][s] >= 0) {
      json a; a["day"] = s / SH; a["shift"] = shiftNames[s % SH]; a["rooms"] = json::array();
      for (int r = 0; r < R; r++) if (sol.nurse[r * NS + s] == n) a["rooms"].push_back(rid[r]);
      jn["assignments"].push_back(a);
    }
    j["nurses"].push_back(jn);
  }
  ofstream os(f); os << j.dump(1) << endl;
}

int main(int argc, char **argv) {
  t0 = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  timeLimit = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  readInstance(argv[1]);
  if (getenv("HWT")) HWT = atoll(getenv("HWT"));
  double tl = min(timeLimit * 0.97, timeLimit - 1.5); if (tl < 0.5) tl = timeLimit * 0.8;
  int nth = 4;
  double RL = getenv("RL") ? atof(getenv("RL")) : 30;
  int strat = getenv("STRAT") ? atoi(getenv("STRAT")) : 1;
  double T0a = getenv("T0") ? atof(getenv("T0")) : 60, T0b = getenv("T0B") ? atof(getenv("T0B")) : 20;
  mutex mtx; Solution gbest; gbest.cost = LLONG_MAX;
  vector<thread> th;
  for (int k = 0; k < nth; k++) th.emplace_back([&, k] {
    int run = 0;
    while (true) {
      double now = elapsed();
      if (now > tl - 0.05) break;
      double end = min(tl, now + RL);
      if (tl - end < RL * 0.5) end = tl;
      Solution start; bool useStart = false;
      if (strat == 1 && run > 0) { lock_guard<mutex> g(mtx); if (gbest.cost < LLONG_MAX) { start = gbest; useStart = true; } }
      Solution r = runSA(seed * 1000 + k * 100 + run + 1, end, useStart ? &start : nullptr, useStart ? T0b : T0a);
      run++;
      lock_guard<mutex> g(mtx);
      if (r.cost < gbest.cost) gbest = r;
    }
  });
  for (auto &x : th) x.join();
  fprintf(stderr, "best cost %lld\n", gbest.cost);
  Solution &best = gbest;
  writeSolution(best, argv[2]);
}
