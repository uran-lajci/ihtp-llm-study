// IHTP solver: simulated annealing over patients + nurse assignments
#include <bits/stdc++.h>
#include "json.hpp"
#include <barrier>
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static const ll HW = 5000;      // per unit of hard violation
static const ll HWM = 50000;    // mandatory unscheduled

struct Inst {
  int D, SPD, NS, P, O, R, T, U, N, AG;
  ll w[9];
  vector<string> shiftNames, ageNames, pid, oid, rid, tid, nid;
  vector<int> gender, age, los;
  vector<vector<int>> wl, sk;
  vector<char> mand;
  vector<int> rel, last, dur, surg, occRoom;
  vector<vector<char>> incompat;
  vector<vector<int>> compat;
  vector<int> cap;
  vector<vector<int>> otAvail, sgMax;
  vector<int> nskill;
  vector<vector<int>> nmax;    // N x NS, -1 if not working
  vector<vector<int>> working; // NS -> nurses
  void load(const string& fn) {
    ifstream is(fn); json j; is >> j;
    D = j["days"]; 
    for (auto& s : j["shift_types"]) shiftNames.push_back(s);
    SPD = shiftNames.size(); NS = D * SPD;
    for (auto& s : j["age_groups"]) ageNames.push_back(s);
    AG = ageNames.size();
    auto& W = j["weights"];
    w[1] = W["room_mixed_age"]; w[2] = W["room_nurse_skill"]; w[3] = W["continuity_of_care"];
    w[4] = W["nurse_eccessive_workload"]; w[5] = W["open_operating_theater"]; w[6] = W["surgeon_transfer"];
    w[7] = W["patient_delay"]; w[8] = W["unscheduled_optional"];
    map<string,int> rmap, smap, tmap, amap;
    for (int i = 0; i < AG; i++) amap[ageNames[i]] = i;
    R = j["rooms"].size();
    for (int i = 0; i < R; i++) { rid.push_back(j["rooms"][i]["id"]); cap.push_back(j["rooms"][i]["capacity"]); rmap[rid[i]] = i; }
    T = j["operating_theaters"].size();
    for (int i = 0; i < T; i++) { tid.push_back(j["operating_theaters"][i]["id"]); otAvail.push_back(j["operating_theaters"][i]["availability"].get<vector<int>>()); }
    U = j["surgeons"].size();
    for (int i = 0; i < U; i++) { smap[j["surgeons"][i]["id"]] = i; sgMax.push_back(j["surgeons"][i]["max_surgery_time"].get<vector<int>>()); }
    P = j["patients"].size(); O = j["occupants"].size();
    for (int i = 0; i < P; i++) {
      auto& p = j["patients"][i];
      pid.push_back(p["id"]);
      gender.push_back(p["gender"] == "A" ? 0 : 1);
      age.push_back(amap[p["age_group"]]);
      los.push_back(p["length_of_stay"]);
      wl.push_back(p["workload_produced"].get<vector<int>>());
      sk.push_back(p["skill_level_required"].get<vector<int>>());
      bool m = p["mandatory"]; mand.push_back(m);
      rel.push_back(p["surgery_release_day"]);
      last.push_back(m ? (int)p["surgery_due_day"] : D - 1);
      dur.push_back(p["surgery_duration"]);
      surg.push_back(smap[p["surgeon_id"]]);
      vector<char> inc(R, 0);
      for (auto& r : p["incompatible_room_ids"]) inc[rmap[r]] = 1;
      incompat.push_back(inc);
      vector<int> c; for (int r = 0; r < R; r++) if (!inc[r]) c.push_back(r);
      compat.push_back(c);
    }
    for (int i = 0; i < O; i++) {
      auto& p = j["occupants"][i];
      oid.push_back(p["id"]);
      gender.push_back(p["gender"] == "A" ? 0 : 1);
      age.push_back(amap[p["age_group"]]);
      los.push_back(p["length_of_stay"]);
      wl.push_back(p["workload_produced"].get<vector<int>>());
      sk.push_back(p["skill_level_required"].get<vector<int>>());
      occRoom.push_back(rmap[p["room_id"]]);
    }
    N = j["nurses"].size();
    nmax.assign(N, vector<int>(NS, -1)); working.assign(NS, {});
    for (int i = 0; i < N; i++) {
      auto& n = j["nurses"][i];
      nid.push_back(n["id"]); nskill.push_back(n["skill_level"]);
      for (auto& ws : n["working_shifts"]) {
        int d = ws["day"]; string sn = ws["shift"];
        int k = find(shiftNames.begin(), shiftNames.end(), sn) - shiftNames.begin();
        nmax[i][d * SPD + k] = ws["max_load"];
      }
    }
    for (int s = 0; s < NS; s++) for (int n = 0; n < N; n++) if (nmax[n][s] >= 0) working[s].push_back(n);
  }
};

struct RNG {
  uint64_t s;
  RNG(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ULL + 12345) {}
  uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
  int operator()(int n) { return (int)(next() % (uint64_t)n); }
  double uni() { return (next() >> 11) * (1.0 / 9007199254740992.0); }
};

struct Sol {
  vector<int> adm, room, ot, nurseOf;
  ll cost = LLONG_MAX;
};

struct State {
  const Inst& I;
  int D, SPD, NS, P, O, R, T, U, N, AG, PO;
  vector<int> adm, room, ot;  // size PO (occupants: adm 0, room fixed)
  vector<int> nurseOf;        // R*NS
  vector<vector<int>> rdList; // R*D
  vector<int> rdA, rdB, rdAge;
  vector<int> nload;          // N*NS
  vector<int> otLoad, sgLoad, sgOt; // T*D, U*D, U*D*T
  vector<int> pnc, pdist;     // PO*N, PO
  ll cost = 0;
  State(const Inst& in) : I(in) {
    D = I.D; SPD = I.SPD; NS = I.NS; P = I.P; O = I.O; R = I.R; T = I.T; U = I.U; N = I.N; AG = I.AG; PO = P + O;
    adm.assign(PO, -1); room.assign(PO, -1); ot.assign(PO, -1);
    nurseOf.assign(R * NS, -1);
    rdList.assign(R * D, {}); rdA.assign(R * D, 0); rdB.assign(R * D, 0); rdAge.assign(R * D * AG, 0);
    nload.assign(N * NS, 0); otLoad.assign(T * D, 0); sgLoad.assign(U * D, 0); sgOt.assign(U * D * T, 0);
    pnc.assign(PO * N, 0); pdist.assign(PO, 0);
  }
  inline ll rdCost(int r, int d) const {
    int k = r * D + d; int a = rdA[k], b = rdB[k];
    ll c = HW * (min(a, b) + max(0, a + b - I.cap[r]));
    const int* ag = &rdAge[k * AG];
    int mn = -1, mx = -1;
    for (int g = 0; g < AG; g++) if (ag[g]) { if (mn < 0) mn = g; mx = g; }
    if (mn >= 0) c += I.w[1] * (mx - mn);
    return c;
  }
  inline ll nCost(int n, int s) const {
    int ex = nload[n * NS + s] - I.nmax[n][s];
    return ex > 0 ? I.w[4] * ex : 0;
  }
  inline ll otCost(int t, int d) const {
    int l = otLoad[t * D + d];
    return (l > 0 ? I.w[5] : 0) + HW * max(0, l - I.otAvail[t][d]);
  }
  inline ll sgCost(int u, int d) const {
    ll c = HW * max(0, sgLoad[u * D + d] - I.sgMax[u][d]);
    int cnt = 0; const int* q = &sgOt[(u * D + d) * T];
    for (int t = 0; t < T; t++) if (q[t]) cnt++;
    if (cnt > 1) c += I.w[6] * (cnt - 1);
    return c;
  }
  inline ll unschedCost(int p) const { return I.mand[p] ? HWM : I.w[8]; }
  inline int skc(int req, int n) const { int x = req - I.nskill[n]; return x > 0 ? x : 0; }

  // room/nurse part of a stay
  ll removeStay(int i) {
    int d0 = adm[i], r = room[i]; ll delta = 0;
    int dend = min(D, d0 + I.los[i]);
    for (int d = d0; d < dend; d++) {
      int k = r * D + d;
      ll bc = rdCost(r, d);
      auto& L = rdList[k];
      for (size_t x = 0; x < L.size(); x++) if (L[x] == i) { L[x] = L.back(); L.pop_back(); break; }
      if (I.gender[i] == 0) rdA[k]--; else rdB[k]--;
      rdAge[k * AG + I.age[i]]--;
      delta += rdCost(r, d) - bc;
      for (int q = 0; q < SPD; q++) {
        int s = d * SPD + q, n = nurseOf[r * NS + s], idx = s - d0 * SPD;
        ll b2 = nCost(n, s);
        nload[n * NS + s] -= I.wl[i][idx];
        delta += nCost(n, s) - b2;
        delta -= I.w[2] * skc(I.sk[i][idx], n);
        pnc[i * N + n]--;
      }
    }
    delta -= I.w[3] * pdist[i]; pdist[i] = 0;
    return delta;
  }
  ll insertStay(int i, int d0, int r) {
    adm[i] = d0; room[i] = r; ll delta = 0;
    int dend = min(D, d0 + I.los[i]);
    for (int d = d0; d < dend; d++) {
      int k = r * D + d;
      ll bc = rdCost(r, d);
      rdList[k].push_back(i);
      if (I.gender[i] == 0) rdA[k]++; else rdB[k]++;
      rdAge[k * AG + I.age[i]]++;
      delta += rdCost(r, d) - bc;
      for (int q = 0; q < SPD; q++) {
        int s = d * SPD + q, n = nurseOf[r * NS + s], idx = s - d0 * SPD;
        ll b2 = nCost(n, s);
        nload[n * NS + s] += I.wl[i][idx];
        delta += nCost(n, s) - b2;
        delta += I.w[2] * skc(I.sk[i][idx], n);
        if (pnc[i * N + n]++ == 0) pdist[i]++;
      }
    }
    delta += I.w[3] * pdist[i];
    return delta;
  }
  ll removeP(int p) {
    int d0 = adm[p], t = ot[p], u = I.surg[p];
    ll delta = removeStay(p);
    ll bc = otCost(t, d0) + sgCost(u, d0);
    otLoad[t * D + d0] -= I.dur[p]; sgLoad[u * D + d0] -= I.dur[p]; sgOt[(u * D + d0) * T + t]--;
    delta += otCost(t, d0) + sgCost(u, d0) - bc;
    delta -= I.w[7] * (d0 - I.rel[p]);
    delta += unschedCost(p);
    adm[p] = -1; room[p] = -1; ot[p] = -1;
    cost += delta;
    return delta;
  }
  ll insertP(int p, int d0, int r, int t) {
    int u = I.surg[p];
    ll delta = insertStay(p, d0, r);
    ot[p] = t;
    ll bc = otCost(t, d0) + sgCost(u, d0);
    otLoad[t * D + d0] += I.dur[p]; sgLoad[u * D + d0] += I.dur[p]; sgOt[(u * D + d0) * T + t]++;
    delta += otCost(t, d0) + sgCost(u, d0) - bc;
    delta += I.w[7] * (d0 - I.rel[p]);
    delta -= unschedCost(p);
    cost += delta;
    return delta;
  }
  ll setNurse(int r, int s, int n2) {
    int n1 = nurseOf[r * NS + s];
    if (n1 == n2) return 0;
    int d = s / SPD; int L = 0; ll delta = 0;
    for (int i : rdList[r * D + d]) {
      int idx = s - adm[i] * SPD;
      L += I.wl[i][idx];
      int req = I.sk[i][idx];
      delta += I.w[2] * (skc(req, n2) - skc(req, n1));
      if (--pnc[i * N + n1] == 0) { pdist[i]--; delta -= I.w[3]; }
      if (pnc[i * N + n2]++ == 0) { pdist[i]++; delta += I.w[3]; }
    }
    ll bc = nCost(n1, s) + nCost(n2, s);
    nload[n1 * NS + s] -= L; nload[n2 * NS + s] += L;
    delta += nCost(n1, s) + nCost(n2, s) - bc;
    nurseOf[r * NS + s] = n2;
    cost += delta;
    return delta;
  }
  ll fullCost(ll* hardOut = nullptr) const {
    ll c = 0, hard = 0;
    for (int r = 0; r < R; r++) for (int d = 0; d < D; d++) {
      int k = r * D + d; hard += min(rdA[k], rdB[k]) + max(0, rdA[k] + rdB[k] - I.cap[r]);
      c += rdCost(r, d);
    }
    for (int n = 0; n < N; n++) for (int s = 0; s < NS; s++) if (I.nmax[n][s] >= 0) c += nCost(n, s);
    for (int t = 0; t < T; t++) for (int d = 0; d < D; d++) { c += otCost(t, d); hard += max(0, otLoad[t * D + d] - I.otAvail[t][d]); }
    for (int u = 0; u < U; u++) for (int d = 0; d < D; d++) { c += sgCost(u, d); hard += max(0, sgLoad[u * D + d] - I.sgMax[u][d]); }
    for (int i = 0; i < PO; i++) {
      if (adm[i] < 0) { c += unschedCost(i); if (I.mand[i]) hard++; continue; }
      c += I.w[3] * pdist[i];
      if (i < P) c += I.w[7] * (adm[i] - I.rel[i]);
      int dend = min(D, adm[i] + I.los[i]);
      for (int s = adm[i] * SPD; s < dend * SPD; s++) c += I.w[2] * skc(I.sk[i][s - adm[i] * SPD], nurseOf[room[i] * NS + s]);
    }
    if (hardOut) *hardOut = hard;
    return c;
  }
  ll hardCount() const { ll h; fullCost(&h); return h; }
  void init(RNG& rng) {
    for (int r = 0; r < R; r++) for (int s = 0; s < NS; s++) {
      auto& w = I.working[s];
      nurseOf[r * NS + s] = w.empty() ? 0 : w[rng(w.size())];
    }
    for (int s = 0; s < NS; s++) for (int r = 0; r < R; r++) nload[nurseOf[r * NS + s] * NS + s] += 0;
    for (int o = 0; o < O; o++) insertStay(P + o, 0, I.occRoom[o]);
    cost = fullCost();
  }
  void loadSol(const Sol& s) {
    // assumes fresh state with nurses set
    for (int r = 0; r < R; r++) for (int q = 0; q < NS; q++) nurseOf[r * NS + q] = s.nurseOf[r * NS + q];
    for (int o = 0; o < O; o++) insertStay(P + o, 0, I.occRoom[o]);
    cost = fullCost();
    for (int p = 0; p < P; p++) if (s.adm[p] >= 0) insertP(p, s.adm[p], s.room[p], s.ot[p]);
  }
  Sol snapshot() const {
    Sol s; s.adm.assign(adm.begin(), adm.begin() + P); s.room.assign(room.begin(), room.begin() + P);
    s.ot.assign(ot.begin(), ot.begin() + P); s.nurseOf = nurseOf; s.cost = cost; return s;
  }
};

static chrono::steady_clock::time_point T_START;
static double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T_START).count(); }

void writeSol(const Inst& I, const Sol& s, const string& fn) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json x; x["id"] = I.pid[p];
    if (s.adm[p] < 0) x["admission_day"] = "none";
    else { x["admission_day"] = s.adm[p]; x["room"] = I.rid[s.room[p]]; x["operating_theater"] = I.tid[s.ot[p]]; }
    j["patients"].push_back(x);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json x; x["id"] = I.nid[n]; x["assignments"] = json::array();
    for (int sft = 0; sft < I.NS; sft++) if (I.nmax[n][sft] >= 0) {
      json a; a["day"] = sft / I.SPD; a["shift"] = I.shiftNames[sft % I.SPD]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (s.nurseOf[r * I.NS + sft] == n) a["rooms"].push_back(I.rid[r]);
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  ofstream os(fn); os << j.dump(1) << endl;
}

struct Worker {
  const Inst& I; RNG rng; double tEnd;
  Sol best; long long iters = 0;
  Worker(const Inst& in, uint64_t seed, double te) : I(in), rng(seed), tEnd(te) {}
  void go(int id, std::barrier<>& bar, mutex& mtx, Sol& gbest) {
    double T0 = getenv("T0") ? atof(getenv("T0")) : 60;
    double now = elapsed();
    double p1 = now + (tEnd - now) * 0.8;
    int nr = max(1, (int)((p1 - now) / 130.0));
    for (int k = 0; k < nr; k++) {
      double e = now + (p1 - now) * (k + 1) / nr;
      run(e, nullptr, T0);
      lock_guard<mutex> lk(mtx);
      fprintf(stderr, "[t%d] run %d best %lld at %.1f\n", id, k, best.cost, elapsed());
      if (best.cost < gbest.cost || gbest.adm.empty()) gbest = best;
    }
    bar.arrive_and_wait();
    Sol st; { lock_guard<mutex> lk(mtx); st = gbest; }
    if (st.cost < LLONG_MAX) run(tEnd, &st, getenv("RF") ? atof(getenv("RF")) : 5.0);
    else run(tEnd, nullptr, T0);
    lock_guard<mutex> lk(mtx);
    fprintf(stderr, "[t%d] refine best %lld\n", id, best.cost);
    if (best.cost < gbest.cost) gbest = best;
  }
  struct NLog { int r, s, n; };
  Sol wbest;
  void run(double tEnd, const Sol* start, double T0) {
    State S(I);
    best = Sol();
    if (start) { S.loadSol(*start); best = S.snapshot(); }
    else {
    S.init(rng);
    // greedy initial: insert mandatory patients at best positions
    vector<int> order(I.P); iota(order.begin(), order.end(), 0);
    sort(order.begin(), order.end(), [&](int a, int b) { return I.mand[a] > I.mand[b] || (I.mand[a] == I.mand[b] && I.last[a] - I.rel[a] < I.last[b] - I.rel[b]); });
    for (int p : order) {
      ll bd = LLONG_MAX; int bd0 = -1, br = -1, bt = -1;
      for (int d = I.rel[p]; d <= I.last[p]; d++) for (int r : I.compat[p]) for (int t = 0; t < I.T; t++) {
        ll dl = S.insertP(p, d, r, t); S.removeP(p);
        if (dl < bd) { bd = dl; bd0 = d; br = r; bt = t; }
      }
      if (bd0 >= 0 && bd < 0) S.insertP(p, bd0, br, bt);
    }
    best = S.snapshot();
    if (S.hardCount() > 0) best.cost = LLONG_MAX;
    }
    double T1 = getenv("T1") ? atof(getenv("T1")) : 0.3;
    double tStart = elapsed(); double dur = max(0.01, tEnd - tStart);
    double temp = T0;
    int NC = getenv("NC") ? atoi(getenv("NC")) : 1, curCyc = 0;
    double RH = getenv("RH") ? atof(getenv("RH")) : 0.3;
    vector<NLog> log; log.reserve(64);
    double PPF = getenv("PPF") ? atof(getenv("PPF")) : 0.0; vector<int> mlist; int LOCALD = getenv("LOCALD") ? atoi(getenv("LOCALD")) : 1; double PNF = getenv("PNF") ? atof(getenv("PNF")) : 0.0;
    vector<vector<int>> bySurg(I.U);
    for (int p = 0; p < I.P; p++) bySurg[I.surg[p]].push_back(p);
    while (true) {
      if ((iters & 255) == 0) {
        double el = elapsed();
        if (el >= tEnd) break;
        double fr = (el - tStart) / dur * NC;
        int cyc = min(NC - 1, (int)fr);
        if (cyc != curCyc) {
          curCyc = cyc;
          if (best.cost < LLONG_MAX && S.cost > best.cost) { S.~State(); new (&S) State(I); S.loadSol(best); }
        }
        fr -= cyc;
        double t0 = cyc == 0 ? T0 : T0 * RH;
        temp = t0 * pow(T1 / t0, fr);
      }
      iters++;
      int mv = rng(100); if (mv >= 11 && mv < 48 && rng.uni() < PNF) mv = 48 + rng(52); if (mv >= 48 && rng.uni() < PPF) mv = 11 + rng(37);
      ll delta = 0;
      if (mv < 8) {
        // replace: unscheduled p takes the place of scheduled q (same surgeon)
        int p = rng(I.P);
        if (S.adm[p] >= 0) continue;
        auto& BS = bySurg[I.surg[p]];
        int q = rng(2) ? BS[rng(BS.size())] : rng(I.P);
        if (q == p || S.adm[q] < 0) continue;
        int qd = S.adm[q], qr = S.room[q], qt = S.ot[q];
        int nd = qd; if (nd < I.rel[p] || nd > I.last[p] || rng(4) == 0) nd = I.rel[p] + rng(I.last[p] - I.rel[p] + 1);
        int nr = qr; if (I.incompat[p][nr] || rng(3) == 0) nr = I.compat[p][rng(I.compat[p].size())];
        int nt = qt; if (rng(4) == 0) nt = rng(I.T);
        delta += S.removeP(q);
        delta += S.insertP(p, nd, nr, nt);
        if (!(delta <= 0 || rng.uni() < exp(-delta / temp))) { S.removeP(p); S.insertP(q, qd, qr, qt); }
      } else if (mv < 11) {
        // OT merge: move all patients of (ot[p], adm[p]) to another OT
        int p = rng(I.P);
        if (S.adm[p] < 0) continue;
        int d = S.adm[p], t1 = S.ot[p], t2 = rng(I.T);
        if (t1 == t2) continue;
        mlist.clear();
        for (int q = 0; q < I.P; q++) if (S.adm[q] == d && S.ot[q] == t1) mlist.push_back(q);
        for (int q : mlist) { int r = S.room[q]; delta += S.removeP(q); delta += S.insertP(q, d, r, t2); }
        if (!(delta <= 0 || rng.uni() < exp(-delta / temp))) {
          for (int q : mlist) { int r = S.room[q]; S.removeP(q); S.insertP(q, d, r, t1); }
        }
      } else if (mv < 38) {
        int p = rng(I.P);
        int od = S.adm[p], orr = S.room[p], ot = S.ot[p];
        if (od >= 0 && !I.mand[p] && rng(10) == 0) {
          delta = S.removeP(p);
          if (delta <= 0 || rng.uni() < exp(-delta / temp)) {} else S.insertP(p, od, orr, ot);
        } else {
          int nd, nr, nt;
          int k = rng(4);
          if (od < 0) k = 3;
          nd = od; nr = orr; nt = ot;
          if (k == 0 || k == 3) {
            if (od >= 0 && LOCALD && rng(2)) { nd = od + (rng(2) ? 1 : -1) * (1 + rng(2)); if (nd < I.rel[p] || nd > I.last[p]) continue; }
            else nd = I.rel[p] + rng(I.last[p] - I.rel[p] + 1);
          }
          if (k == 1 || k == 3) nr = I.compat[p][rng(I.compat[p].size())];
          if (k == 2 || k == 3) nt = rng(I.T);
          if (nd == od && nr == orr && nt == ot) continue;
          if (od >= 0) delta += S.removeP(p);
          delta += S.insertP(p, nd, nr, nt);
          if (!(delta <= 0 || rng.uni() < exp(-delta / temp))) {
            S.removeP(p); if (od >= 0) S.insertP(p, od, orr, ot);
          }
        }
      } else if (mv < 45) {
        // swap two scheduled patients' (day, room, ot) or room only
        int p = rng(I.P), q = rng(I.P);
        if (p == q || S.adm[p] < 0 || S.adm[q] < 0) continue;
        int pd = S.adm[p], pr = S.room[p], pt = S.ot[p], qd = S.adm[q], qr = S.room[q], qt = S.ot[q];
        int npd = pd, nqd = qd, npt = pt, nqt = qt;
        bool full = rng(2);
        if (full) { npd = qd; nqd = pd; npt = qt; nqt = pt; if (npd < I.rel[p] || npd > I.last[p] || nqd < I.rel[q] || nqd > I.last[q]) continue; }
        if (I.incompat[p][qr] || I.incompat[q][pr]) continue;
        if (pr == qr && !full) continue;
        delta += S.removeP(p); delta += S.removeP(q);
        delta += S.insertP(p, npd, qr, npt); delta += S.insertP(q, nqd, pr, nqt);
        if (!(delta <= 0 || rng.uni() < exp(-delta / temp))) {
          S.removeP(p); S.removeP(q); S.insertP(p, pd, pr, pt); S.insertP(q, qd, qr, qt);
        }
      } else {
        // nurse moves at an occupied room-shift
        int i = rng(S.PO);
        if (S.adm[i] < 0) continue;
        int dend = min(I.D, S.adm[i] + I.los[i]);
        int s = S.adm[i] * I.SPD + rng((dend - S.adm[i]) * I.SPD);
        int r = S.room[i];
        auto& W = I.working[s];
        if (W.size() < 2) continue;
        log.clear();
        int k = rng(12);
        if (k >= 10) {
          // patient-centric: assign nurse n2 to all shifts of i's stay where n2 works
          int a0 = S.adm[i] * I.SPD, a1 = dend * I.SPD;
          int n2 = (k == 10) ? S.nurseOf[r * I.NS + a0 + rng(a1 - a0)] : W[rng(W.size())];
          for (int ss = a0; ss < a1; ss++) {
            if (I.nmax[n2][ss] < 0) continue;
            int cur = S.nurseOf[r * I.NS + ss];
            if (cur == n2) continue;
            log.push_back({r, ss, cur});
            delta += S.setNurse(r, ss, n2);
          }
          if (log.empty()) continue;
        } else if (k < 4) {
          int n2 = W[rng(W.size())];
          log.push_back({r, s, S.nurseOf[r * I.NS + s]});
          delta += S.setNurse(r, s, n2);
        } else if (k < 5) {
          int r2 = rng(I.R); if (r2 == r) continue;
          int len = 2 + rng(10);
          int s0 = max(0, s - rng(len)), s1 = min(I.NS, s0 + len);
          for (int ss = s0; ss < s1; ss++) {
            int n1 = S.nurseOf[r * I.NS + ss], n2 = S.nurseOf[r2 * I.NS + ss];
            if (n1 == n2) continue;
            log.push_back({r, ss, n1}); log.push_back({r2, ss, n2});
            delta += S.setNurse(r, ss, n2); delta += S.setNurse(r2, ss, n1);
          }
          if (log.empty()) continue;
        } else if (k < 7) {
          int r2 = rng(I.R); if (r2 == r) continue;
          int n1 = S.nurseOf[r * I.NS + s], n2 = S.nurseOf[r2 * I.NS + s];
          if (n1 == n2) continue;
          log.push_back({r, s, n1}); log.push_back({r2, s, n2});
          delta += S.setNurse(r, s, n2); delta += S.setNurse(r2, s, n1);
        } else {
          // chain: set nurse n (one already caring patient i, or random) for consecutive shifts in i's stay
          int n2 = (rng(2) && S.adm[i] >= 0) ? S.nurseOf[r * I.NS + S.adm[i] * I.SPD + rng((dend - S.adm[i]) * I.SPD)] : W[rng(W.size())];
          int len = 2 + rng(8);
          int dir = rng(2) ? 1 : -1;
          for (int x = 0, ss = s; x < len && ss >= 0 && ss < I.NS; x++, ss += dir) {
            if (I.nmax[n2][ss] < 0) continue;
            int cur = S.nurseOf[r * I.NS + ss];
            if (cur == n2) continue;
            log.push_back({r, ss, cur});
            delta += S.setNurse(r, ss, n2);
          }
          if (log.empty()) continue;
        }
        if (!(delta <= 0 || rng.uni() < exp(-delta / temp))) {
          for (int x = log.size() - 1; x >= 0; x--) S.setNurse(log[x].r, log[x].s, log[x].n);
        }
      }
      if (S.cost < best.cost) {
        if (S.hardCount() == 0) best = S.snapshot();
      }
    }
    ll fc = S.fullCost();
    if (fc != S.cost) fprintf(stderr, "COST MISMATCH %lld vs %lld\n", fc, S.cost);
    if (best.cost < wbest.cost || wbest.adm.empty()) wbest = best;
  }
};

int main(int argc, char** argv) {
  T_START = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  Inst I; I.load(argv[1]);
  double tl = atof(argv[3]); uint64_t seed = atoll(argv[4]);
  double tEnd = tl - min(5.0, 0.05 * tl) - 0.3;
  int NT = getenv("NT") ? atoi(getenv("NT")) : 4;
  vector<unique_ptr<Worker>> ws;
  for (int t = 0; t < NT; t++) ws.emplace_back(new Worker(I, seed * 1000 + t + 1, tEnd));
  vector<thread> th;
  std::barrier<> bar(NT); mutex mtx; Sol gbest;
  for (int t = 0; t < NT; t++) th.emplace_back([&, t] { ws[t]->go(t, bar, mtx, gbest); });
  for (auto& x : th) x.join();
  writeSol(I, gbest, argv[2]);
  fprintf(stderr, "best %lld time %.1f\n", gbest.cost, elapsed());
  return 0;
}
