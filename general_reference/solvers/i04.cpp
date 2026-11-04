// IHTP solver: simulated annealing over patients + nurse assignments with incremental evaluation.
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static chrono::steady_clock::time_point T_START;
static double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T_START).count(); }

struct Inst {
  int D, S3, NS, SK, AG, P, O, PT, R, N, T, U; // PT = P + O
  ll w_age, w_skill, w_cont, w_exc, w_open, w_trans, w_delay, w_unsch;
  vector<string> shiftNames, ageNames;
  vector<string> pid, rid, tid, nid, uid;
  // patient/occupant (index < P patients, P..PT-1 occupants)
  vector<int> mand, gender, age, los, rel, due, dur, surg;
  vector<vector<int>> wl, req; // per relative shift
  vector<vector<char>> incompat; // [p][r]
  vector<int> occRoom;
  vector<vector<int>> umax; // surgeon day
  vector<vector<int>> tavail; // ot day
  vector<int> cap;
  vector<int> nskill;
  vector<vector<int>> nmax; // [n][s] -1 if not working
  vector<vector<int>> working; // [s] list of nurses
  vector<vector<int>> compatRooms; // [p]
};
Inst I;
ll HW = 2000;

void readInst(const string& fn) {
  ifstream is(fn); json j; is >> j;
  Inst& in = I;
  in.D = j["days"]; in.SK = j["skill_levels"];
  for (auto& s : j["shift_types"]) in.shiftNames.push_back(s);
  for (auto& s : j["age_groups"]) in.ageNames.push_back(s);
  in.S3 = in.shiftNames.size(); in.NS = in.D * in.S3; in.AG = in.ageNames.size();
  auto& w = j["weights"];
  in.w_age = w["room_mixed_age"]; in.w_skill = w["room_nurse_skill"]; in.w_cont = w["continuity_of_care"];
  in.w_exc = w["nurse_eccessive_workload"]; in.w_open = w["open_operating_theater"]; in.w_trans = w["surgeon_transfer"];
  in.w_delay = w["patient_delay"]; in.w_unsch = w["unscheduled_optional"];
  map<string,int> rmap, umap, ag;
  for (int a = 0; a < in.AG; a++) ag[in.ageNames[a]] = a;
  for (auto& r : j["rooms"]) { rmap[r["id"]] = in.rid.size(); in.rid.push_back(r["id"]); in.cap.push_back(r["capacity"]); }
  in.R = in.rid.size();
  for (auto& u : j["surgeons"]) { umap[u["id"]] = in.uid.size(); in.uid.push_back(u["id"]); in.umax.push_back(u["max_surgery_time"].get<vector<int>>()); }
  in.U = in.uid.size();
  for (auto& t : j["operating_theaters"]) { in.tid.push_back(t["id"]); in.tavail.push_back(t["availability"].get<vector<int>>()); }
  in.T = in.tid.size();
  in.P = j["patients"].size(); in.O = j["occupants"].size(); in.PT = in.P + in.O;
  auto addCommon = [&](json& p) {
    in.pid.push_back(p["id"]);
    in.gender.push_back(p["gender"] == "A" ? 0 : 1);
    in.age.push_back(ag[p["age_group"]]);
    in.los.push_back(p["length_of_stay"]);
    in.wl.push_back(p["workload_produced"].get<vector<int>>());
    in.req.push_back(p["skill_level_required"].get<vector<int>>());
  };
  for (auto& p : j["patients"]) {
    addCommon(p);
    in.mand.push_back(p["mandatory"].get<bool>());
    in.rel.push_back(p["surgery_release_day"]);
    in.due.push_back(p.contains("surgery_due_day") ? p["surgery_due_day"].get<int>() : in.D - 1);
    in.dur.push_back(p["surgery_duration"]);
    in.surg.push_back(umap[p["surgeon_id"]]);
    vector<char> inc(in.R, 0);
    if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
      for (auto& r : p["incompatible_room_ids"]) inc[rmap[r]] = 1;
    in.incompat.push_back(inc);
    in.occRoom.push_back(-1);
  }
  for (auto& p : j["occupants"]) {
    addCommon(p);
    in.mand.push_back(1); in.rel.push_back(0); in.due.push_back(0); in.dur.push_back(0); in.surg.push_back(-1);
    in.incompat.push_back(vector<char>(in.R, 0));
    in.occRoom.push_back(rmap[p["room_id"]]);
  }
  for (int p = 0; p < in.P; p++) { in.due[p] = min(in.due[p], in.D - 1); if (in.rel[p] > in.due[p]) in.due[p] = in.rel[p]; }
  for (int p = 0; p < in.P; p++) {
    vector<int> cr;
    for (int r = 0; r < in.R; r++) if (!in.incompat[p][r]) cr.push_back(r);
    if (cr.empty()) for (int r = 0; r < in.R; r++) cr.push_back(r);
    in.compatRooms.push_back(cr);
  }
  map<string,int> sm; for (int s = 0; s < in.S3; s++) sm[in.shiftNames[s]] = s;
  in.working.assign(in.NS, {});
  for (auto& n : j["nurses"]) {
    in.nid.push_back(n["id"]); in.nskill.push_back(n["skill_level"]);
    vector<int> mx(in.NS, -1);
    for (auto& ws : n["working_shifts"]) { int s = ws["day"].get<int>() * in.S3 + sm[ws["shift"]]; mx[s] = ws["max_load"]; }
    in.nmax.push_back(mx);
  }
  in.N = in.nid.size();
  for (int n = 0; n < in.N; n++) for (int s = 0; s < in.NS; s++) if (I.nmax[n][s] >= 0) in.working[s].push_back(n);
}

struct RNG {
  uint64_t s;
  RNG(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ULL + 12345) {}
  uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
  int nextInt(int n) { return (int)(next() % (uint64_t)n); }
  double nextDouble() { return (next() >> 11) * (1.0 / 9007199254740992.0); }
};

struct Sol {
  // decision
  vector<int> adm, room, ot; // adm -1 = unscheduled
  vector<vector<int>> nurse; // [r][s]
  // state
  vector<vector<vector<int>>> rdList; // [r][d] patients
  vector<vector<int>> rdA, rdB; // gender counts
  vector<vector<vector<int>>> rdAge; // [r][d][ag]
  vector<vector<int>> roomLoad; // [r][s]
  vector<vector<int>> nload; // [n][s]
  vector<vector<int>> otLoad, otCnt; // [t][d]
  vector<vector<int>> uLoad; // [u][d]
  vector<vector<vector<int>>> uOt; // [u][d][t]
  vector<vector<short>> cnt; // [p][n]
  ll cost = 0, hard = 0; // cost includes HW*hard

  void init() {
    int D = I.D, NS = I.NS, R = I.R;
    adm.assign(I.PT, -1); room.assign(I.PT, -1); ot.assign(I.PT, -1);
    nurse.assign(R, vector<int>(NS, -1));
    rdList.assign(R, vector<vector<int>>(D));
    rdA.assign(R, vector<int>(D, 0)); rdB = rdA;
    rdAge.assign(R, vector<vector<int>>(D, vector<int>(I.AG, 0)));
    roomLoad.assign(R, vector<int>(NS, 0));
    nload.assign(I.N, vector<int>(NS, 0));
    otLoad.assign(I.T, vector<int>(D, 0)); otCnt = otLoad;
    uLoad.assign(I.U, vector<int>(D, 0));
    uOt.assign(I.U, vector<vector<int>>(D, vector<int>(I.T, 0)));
    cnt.assign(I.PT, vector<short>(I.N, 0));
    cost = 0; hard = 0;
    for (int p = 0; p < I.P; p++) if (!I.mand[p]) cost += I.w_unsch;
  }
  ll rdCost(int r, int d) const {
    ll c = 0;
    int n = rdList[r][d].size();
    if (n > I.cap[r]) c += HW * (n - I.cap[r]);
    c += HW * min(rdA[r][d], rdB[r][d]);
    if (n > 1) {
      int mn = -1, mx = -1;
      for (int a = 0; a < I.AG; a++) if (rdAge[r][d][a]) { if (mn < 0) mn = a; mx = a; }
      c += I.w_age * (mx - mn);
    }
    return c;
  }
  inline ll excCost(int n, int s) const { int e = nload[n][s] - I.nmax[n][s]; return e > 0 ? I.w_exc * e : 0; }
  ll otCost(int t, int d) const {
    ll c = 0; int e = otLoad[t][d] - I.tavail[t][d]; if (e > 0) c += HW * e;
    if (otCnt[t][d] > 0) c += I.w_open; return c;
  }
  ll uCost(int u, int d) const {
    ll c = 0; int e = uLoad[u][d] - I.umax[u][d]; if (e > 0) c += HW * e;
    int k = 0; for (int t = 0; t < I.T; t++) if (uOt[u][d][t]) k++;
    if (k > 1) c += I.w_trans * (k - 1); return c;
  }
  // add (sign=+1) or remove (sign=-1) patient p with current adm/room/ot fields
  void place(int p, int sign) {
    int d0 = adm[p], r = room[p], t = ot[p];
    int end = min(I.D, d0 + I.los[p]);
    const vector<int>& wl = I.wl[p]; const vector<int>& rq = I.req[p];
    for (int d = d0; d < end; d++) {
      cost -= rdCost(r, d);
      auto& L = rdList[r][d];
      if (sign > 0) L.push_back(p); else { for (size_t i = 0; i < L.size(); i++) if (L[i] == p) { L[i] = L.back(); L.pop_back(); break; } }
      if (I.gender[p] == 0) rdA[r][d] += sign; else rdB[r][d] += sign;
      rdAge[r][d][I.age[p]] += sign;
      cost += rdCost(r, d);
      for (int k = 0; k < I.S3; k++) {
        int s = d * I.S3 + k, rs = s - d0 * I.S3;
        int n = nurse[r][s];
        roomLoad[r][s] += sign * wl[rs];
        if (n >= 0) {
          cost -= excCost(n, s); nload[n][s] += sign * wl[rs]; cost += excCost(n, s);
          int def = rq[rs] - I.nskill[n]; if (def > 0) cost += sign * I.w_skill * def;
          if (sign > 0) { if (cnt[p][n]++ == 0) cost += I.w_cont; }
          else { if (--cnt[p][n] == 0) cost -= I.w_cont; }
        } else hard += 0; // not used: always assign nurses
      }
    }
    if (p < I.P) {
      int u = I.surg[p];
      cost -= otCost(t, d0) + uCost(u, d0);
      otLoad[t][d0] += sign * I.dur[p]; otCnt[t][d0] += sign;
      uLoad[u][d0] += sign * I.dur[p]; uOt[u][d0][t] += sign;
      cost += otCost(t, d0) + uCost(u, d0);
      if (!I.mand[p]) cost -= sign * I.w_unsch;
      cost += sign * I.w_delay * (d0 - I.rel[p]);
    }
  }
  void assignP(int p, int d, int r, int t) { // p currently unscheduled
    adm[p] = d; room[p] = r; ot[p] = t; place(p, 1);
  }
  void unassignP(int p) { place(p, -1); adm[p] = -1; }
  void setNurse(int r, int s, int nn) {
    int o = nurse[r][s]; if (o == nn) return;
    int d = s / I.S3;
    int rl = roomLoad[r][s];
    if (o >= 0) { cost -= excCost(o, s); nload[o][s] -= rl; cost += excCost(o, s); }
    cost -= excCost(nn, s); nload[nn][s] += rl; cost += excCost(nn, s);
    for (int p : rdList[r][d]) {
      int rs = s - adm[p] * I.S3; int q = I.req[p][rs];
      if (o >= 0) {
        int def = q - I.nskill[o]; if (def > 0) cost -= I.w_skill * def;
        if (--cnt[p][o] == 0) cost -= I.w_cont;
      }
      int def = q - I.nskill[nn]; if (def > 0) cost += I.w_skill * def;
      if (cnt[p][nn]++ == 0) cost += I.w_cont;
    }
    nurse[r][s] = nn;
  }
  ll fullCost() const; // for check
  bool feasible() const;
};

// Recompute from scratch for verification
ll recompute(const Sol& s0) {
  Sol s; s.init();
  for (int r = 0; r < I.R; r++) for (int t = 0; t < I.NS; t++) s.nurse[r][t] = s0.nurse[r][t];
  for (int p = I.P; p < I.PT; p++) { s.adm[p] = 0; s.room[p] = I.occRoom[p]; s.place(p, 1); }
  for (int p = 0; p < I.P; p++) if (s0.adm[p] >= 0) s.assignP(p, s0.adm[p], s0.room[p], s0.ot[p]);
  return s.cost;
}
bool Sol::feasible() const {
  for (int r = 0; r < I.R; r++) for (int d = 0; d < I.D; d++) {
    if ((int)rdList[r][d].size() > I.cap[r]) return false;
    if (rdA[r][d] > 0 && rdB[r][d] > 0) return false;
  }
  for (int t = 0; t < I.T; t++) for (int d = 0; d < I.D; d++) if (otLoad[t][d] > I.tavail[t][d]) return false;
  for (int u = 0; u < I.U; u++) for (int d = 0; d < I.D; d++) if (uLoad[u][d] > I.umax[u][d]) return false;
  for (int p = 0; p < I.P; p++) {
    if (I.mand[p] && adm[p] < 0) return false;
    if (adm[p] >= 0 && (adm[p] < I.rel[p] || adm[p] > I.due[p] || I.incompat[p][room[p]])) return false;
  }
  for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) if (nurse[r][s] < 0 || I.nmax[nurse[r][s]][s] < 0) return false;
  return true;
}

void writeSol(const Sol& so, const string& fn) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json jp; jp["id"] = I.pid[p];
    if (so.adm[p] >= 0) { jp["admission_day"] = so.adm[p]; jp["room"] = I.rid[so.room[p]]; jp["operating_theater"] = I.tid[so.ot[p]]; }
    else jp["admission_day"] = "none";
    j["patients"].push_back(jp);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json jn; jn["id"] = I.nid[n]; jn["assignments"] = json::array();
    for (int s = 0; s < I.NS; s++) if (I.nmax[n][s] >= 0) {
      json a; a["day"] = s / I.S3; a["shift"] = I.shiftNames[s % I.S3]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (so.nurse[r][s] == n) a["rooms"].push_back(I.rid[r]);
      jn["assignments"].push_back(a);
    }
    j["nurses"].push_back(jn);
  }
  string tmp = fn + ".tmp";
  { ofstream os(tmp); os << j.dump(1) << endl; }
  rename(tmp.c_str(), fn.c_str());
}

mutex gmu;
ll gBestCost = LLONG_MAX;
Sol gBest;
bool gHave = false;
double DEADLINE;

void buildInitial(Sol& s, RNG& rng) {
  s.init();
  for (int r = 0; r < I.R; r++) for (int t = 0; t < I.NS; t++) {
    auto& W = I.working[t];
    int n = W.empty() ? 0 : W[rng.nextInt(W.size())];
    // prefer previous shift-type nurse for continuity
    if (t >= I.S3 && I.nmax[s.nurse[r][t - I.S3]][t] >= 0 && rng.nextInt(2)) n = s.nurse[r][t - I.S3];
    s.nurse[r][t] = n;
  }
  for (int p = I.P; p < I.PT; p++) { s.adm[p] = 0; s.room[p] = I.occRoom[p]; s.place(p, 1); }
  if (getenv("INIT")) {
    ifstream is(getenv("INIT")); json j; is >> j;
    map<string,int> pm, rm, tm, nm;
    for (int p = 0; p < I.P; p++) pm[I.pid[p]] = p;
    for (int r = 0; r < I.R; r++) rm[I.rid[r]] = r;
    for (int t = 0; t < I.T; t++) tm[I.tid[t]] = t;
    for (int n = 0; n < I.N; n++) nm[I.nid[n]] = n;
    for (auto& jn : j["nurses"]) for (auto& a : jn["assignments"]) for (auto& r : a["rooms"]) {
      int sh = a["day"].get<int>() * I.S3 + (find(I.shiftNames.begin(), I.shiftNames.end(), a["shift"].get<string>()) - I.shiftNames.begin());
      s.setNurse(rm[r], sh, nm[jn["id"]]);
    }
    for (auto& jp : j["patients"]) if (!jp["admission_day"].is_string()) s.assignP(pm[jp["id"]], jp["admission_day"], rm[jp["room"]], tm[jp["operating_theater"]]);
    return;
  }
  vector<int> order;
  for (int p = 0; p < I.P; p++) order.push_back(p);
  shuffle(order.begin(), order.end(), std::mt19937(rng.next()));
  stable_sort(order.begin(), order.end(), [&](int a, int b) { if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b]; return I.due[a] - I.rel[a] < I.due[b] - I.rel[b]; });
  for (int p : order) {
    ll best = LLONG_MAX; int bd = -1, br = -1, bt = -1;
    for (int d = I.rel[p]; d <= I.due[p]; d++) for (int r : I.compatRooms[p]) for (int t = 0; t < I.T; t++) {
      ll c0 = s.cost; s.assignP(p, d, r, t); ll dc = s.cost - c0; s.unassignP(p);
      if (dc < best) { best = dc; bd = d; br = r; bt = t; }
    }
    if (bd < 0) continue;
    if (I.mand[p] || best < 0) s.assignP(p, bd, br, bt);
  }
}

ll gFbCost = LLONG_MAX; Sol gFb;
void offerFallback(const Sol& s) {
  lock_guard<mutex> lk(gmu);
  if (s.cost < gFbCost) { gFbCost = s.cost; gFb = s; }
}
void offerBest(const Sol& s) {
  lock_guard<mutex> lk(gmu);
  if (s.cost < gBestCost) { gBestCost = s.cost; gBest = s; gHave = true; }
}

struct NUndo { int r, s, n; };

void runSA(int tid, uint64_t seed, double tStart, double tEnd) {
  RNG rng(seed);
  Sol s; buildInitial(s, rng);
  Sol best = s; ll bestCost = s.feasible() ? s.cost : LLONG_MAX;
  if (bestCost < LLONG_MAX) offerBest(s);
  vector<int> sched, opt;
  vector<NUndo> nlog; nlog.reserve(64);
  double T0 = getenv("T0") ? atof(getenv("T0")) : 20, T1 = getenv("T1") ? atof(getenv("T1")) : 0.2;
  { const double mult[4] = {1.0, 0.5, 2.0, 1.0}; T0 *= mult[tid & 3]; }
  double T = T0;
  ll it = 0;
  double now = elapsed();
  int NC = getenv("NC") ? atoi(getenv("NC")) : 1;
  double cycleLen = max(1.0, (tEnd - now) / NC);
  if (getenv("CL")) cycleLen = atof(getenv("CL"));
  double cycStart = now;
  int P = I.P;
  static bool PH2 = getenv("PH2");
  vector<vector<int>> surgP(I.U); for (int p = 0; p < P; p++) surgP[I.surg[p]].push_back(p);
  vector<int> optList; for (int p = 0; p < P; p++) if (!I.mand[p]) optList.push_back(p);
  while (true) {
    if ((it & 255) == 0) {
      now = elapsed();
      if (now >= tEnd) break;
      double frac = (now - cycStart) / cycleLen;
      if (frac >= 1.0) { // new cycle: restart from best
        cycStart = now; frac = 0;
        if (getenv("FRESH")) { buildInitial(s, rng); }
        else if (getenv("SHARE")) { lock_guard<mutex> lk(gmu); if (gHave) { s = gBest; best = gBest; bestCost = gBestCost; } }
        else if (bestCost < LLONG_MAX) s = best;
      }
      T = T0 * pow(T1 / T0, frac);
    }
    it++;
    ll c0 = s.cost;
    int mv = rng.nextInt(100); static int PM0 = getenv("PM") ? atoi(getenv("PM")) : 40; int PM = PM0;
    if (PH2 && now > tStart + 0.6 * (tEnd - tStart)) PM = 0;
    if (mv < PM) {
      // patient moves
      int type = rng.nextInt(10);
      if (type < 6) {
        int p = rng.nextInt(P);
        if (s.adm[p] < 0) {
          if (I.mand[p]) continue;
          int d = I.rel[p] + rng.nextInt(I.due[p] - I.rel[p] + 1);
          auto& cr = I.compatRooms[p]; int r = cr[rng.nextInt(cr.size())];
          int t = rng.nextInt(I.T);
          s.assignP(p, d, r, t);
          ll dl = s.cost - c0;
          if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else s.unassignP(p);
        } else {
          int od = s.adm[p], orr = s.room[p], ot = s.ot[p];
          int k = rng.nextInt(8);
          int d = od, r = orr, t = ot;
          if (k == 0 && !I.mand[p]) {
            s.unassignP(p);
            ll dl = s.cost - c0;
            if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else s.assignP(p, od, orr, ot);
            goto done;
          }
          if (k <= 2) d = I.rel[p] + rng.nextInt(I.due[p] - I.rel[p] + 1);
          else if (k <= 4) { auto& cr = I.compatRooms[p]; r = cr[rng.nextInt(cr.size())]; }
          else if (k == 5) t = rng.nextInt(I.T);
          else if (k == 6) { d = max(I.rel[p], min(I.due[p], od + (rng.nextInt(2) ? 1 : -1))); }
          else { d = I.rel[p] + rng.nextInt(I.due[p] - I.rel[p] + 1); auto& cr = I.compatRooms[p]; r = cr[rng.nextInt(cr.size())]; t = rng.nextInt(I.T); }
          if (d == od && r == orr && t == ot) continue;
          s.unassignP(p); s.assignP(p, d, r, t);
          ll dl = s.cost - c0;
          if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else { s.unassignP(p); s.assignP(p, od, orr, ot); }
        }
      } else if (type == 6 && rng.nextInt(2)) {
        // same-surgeon day swap (rooms kept, OT swapped)
        int p = rng.nextInt(P); if (s.adm[p] < 0) continue;
        auto& L = surgP[I.surg[p]]; int q = L[rng.nextInt(L.size())];
        if (q == p || s.adm[q] < 0) continue;
        int pd = s.adm[p], pr = s.room[p], pt = s.ot[p], qd = s.adm[q], qr = s.room[q], qt = s.ot[q];
        if (pd == qd) continue;
        if (qd < I.rel[p] || qd > I.due[p] || pd < I.rel[q] || pd > I.due[q]) continue;
        s.unassignP(p); s.unassignP(q);
        s.assignP(p, qd, pr, qt); s.assignP(q, pd, qr, pt);
        ll dl = s.cost - c0;
        if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else {
          s.unassignP(p); s.unassignP(q); s.assignP(p, pd, pr, pt); s.assignP(q, qd, qr, qt);
        }
      } else if (type == 6) {
        // move to random day with best room
        int p = rng.nextInt(P); if (s.adm[p] < 0) continue;
        int pd = s.adm[p], pr = s.room[p], pt = s.ot[p];
        int d = I.rel[p] + rng.nextInt(I.due[p] - I.rel[p] + 1);
        int t = rng.nextInt(2) ? pt : rng.nextInt(I.T);
        s.unassignP(p);
        ll bc = LLONG_MAX; int br = -1;
        for (int r : I.compatRooms[p]) { s.assignP(p, d, r, t); if (s.cost < bc) { bc = s.cost; br = r; } s.unassignP(p); }
        s.assignP(p, d, br, t);
        ll dl = s.cost - c0;
        if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else { s.unassignP(p); s.assignP(p, pd, pr, pt); }
      } else if (type < 8) {
        // swap rooms of two scheduled patients / or swap full assignment
        int p = rng.nextInt(P), q = rng.nextInt(P);
        if (p == q || s.adm[p] < 0 || s.adm[q] < 0) continue;
        int pd = s.adm[p], pr = s.room[p], pt = s.ot[p], qd = s.adm[q], qr = s.room[q], qt = s.ot[q];
        bool full = rng.nextInt(2);
        int npd = pd, nqd = qd, npt = pt, nqt = qt;
        if (full) {
          if (qd < I.rel[p] || qd > I.due[p] || pd < I.rel[q] || pd > I.due[q]) continue;
          npd = qd; nqd = pd; npt = qt; nqt = pt;
        }
        if (I.incompat[p][qr] || I.incompat[q][pr]) continue;
        if (!full && pr == qr) continue;
        s.unassignP(p); s.unassignP(q);
        s.assignP(p, npd, qr, npt); s.assignP(q, nqd, pr, nqt);
        ll dl = s.cost - c0;
        if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else {
          s.unassignP(p); s.unassignP(q); s.assignP(p, pd, pr, pt); s.assignP(q, qd, qr, qt);
        }
      } else {
        // swap scheduled optional with unscheduled optional
        if (optList.size() < 2) continue;
        int p = optList[rng.nextInt(optList.size())], q = optList[rng.nextInt(optList.size())];
        if (s.adm[p] < 0 || s.adm[q] >= 0) continue;
        int pd = s.adm[p], pr = s.room[p], pt = s.ot[p];
        int d = max(I.rel[q], min(I.due[q], pd));
        int r = pr; if (I.incompat[q][r]) { auto& cr = I.compatRooms[q]; r = cr[rng.nextInt(cr.size())]; }
        s.unassignP(p); s.assignP(q, d, r, pt);
        ll dl = s.cost - c0;
        if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else { s.unassignP(q); s.assignP(p, pd, pr, pt); }
      }
    } else {
      nlog.clear();
      int type = rng.nextInt(10);
      if (type < 4) {
        int r = rng.nextInt(I.R), sh = rng.nextInt(I.NS);
        auto& W = I.working[sh]; if (W.size() < 2) continue;
        int n = W[rng.nextInt(W.size())]; if (n == s.nurse[r][sh]) continue;
        nlog.push_back({r, sh, s.nurse[r][sh]}); s.setNurse(r, sh, n);
      } else if (type < 6) {
        int sh = rng.nextInt(I.NS); int r1 = rng.nextInt(I.R), r2 = rng.nextInt(I.R);
        int n1 = s.nurse[r1][sh], n2 = s.nurse[r2][sh]; if (n1 == n2) continue;
        nlog.push_back({r1, sh, n1}); nlog.push_back({r2, sh, n2});
        s.setNurse(r1, sh, n2); s.setNurse(r2, sh, n1);
      } else if (type == 8) {
        int p = rng.nextInt(I.PT);
        if (s.adm[p] < 0) continue;
        int r = s.room[p], a = s.adm[p] * I.S3, b = min(I.D, s.adm[p] + I.los[p]) * I.S3;
        int sh = a + rng.nextInt(b - a);
        auto& W = I.working[sh]; if (W.empty()) continue;
        int n = W[rng.nextInt(W.size())];
        for (int x = a; x < b; x++) if (I.nmax[n][x] >= 0 && s.nurse[r][x] != n) { nlog.push_back({r, x, s.nurse[r][x]}); s.setNurse(r, x, n); }
        if (nlog.empty()) continue;
      } else if (type == 9) {
        int r1 = rng.nextInt(I.R), r2 = rng.nextInt(I.R); if (r1 == r2) continue;
        int L = 2 + rng.nextInt(20);
        int a = rng.nextInt(I.NS), b = min(I.NS, a + L);
        for (int x = a; x < b; x++) {
          int n1 = s.nurse[r1][x], n2 = s.nurse[r2][x]; if (n1 == n2) continue;
          nlog.push_back({r1, x, n1}); nlog.push_back({r2, x, n2});
          s.setNurse(r1, x, n2); s.setNurse(r2, x, n1);
        }
        if (nlog.empty()) continue;
      } else {
        // block: assign nurse n to room r across a range of shifts where n works
        int r = rng.nextInt(I.R), sh = rng.nextInt(I.NS);
        auto& W = I.working[sh]; if (W.empty()) continue;
        int n = W[rng.nextInt(W.size())];
        int L = 2 + rng.nextInt(22);
        int a = max(0, sh - rng.nextInt(L)), b = min(I.NS, a + L);
        for (int x = a; x < b; x++) if (I.nmax[n][x] >= 0 && s.nurse[r][x] != n) { nlog.push_back({r, x, s.nurse[r][x]}); s.setNurse(r, x, n); }
        if (nlog.empty()) continue;
      }
      ll dl = s.cost - c0;
      if (dl <= 0 || rng.nextDouble() < exp(-dl / T)) {} else {
        for (int i = (int)nlog.size() - 1; i >= 0; i--) s.setNurse(nlog[i].r, nlog[i].s, nlog[i].n);
      }
    }
  done:
    if (s.cost < bestCost && s.cost < c0) {
      if (s.feasible()) { bestCost = s.cost; best = s; offerBest(s); }
    }
  }
  if (bestCost == LLONG_MAX) offerFallback(s);
  fprintf(stderr, "thread %d iters %lld best %lld\n", tid, it, bestCost);
}

int main(int argc, char** argv) {
  T_START = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  string inF = argv[1], outF = argv[2];
  double tl = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
  readInst(inF);
  if (getenv("HW")) HW = atoll(getenv("HW"));
  DEADLINE = max(0.5, tl - max(1.5, tl * 0.01));
  int NT = 4;
  vector<thread> th;
  for (int i = 0; i < NT; i++) th.emplace_back(runSA, i, seed * 1000 + i + 1, elapsed(), DEADLINE);
  for (auto& t : th) t.join();
  if (gHave) {
    ll rc = recompute(gBest);
    fprintf(stderr, "best %lld recomputed %lld\n", gBestCost, rc);
    writeSol(gBest, outF);
  } else {
    fprintf(stderr, "no feasible solution found\n");
    if (gFbCost < LLONG_MAX) writeSol(gFb, outF);
    else { RNG rng(seed); Sol s; buildInitial(s, rng); writeSol(s, outF); }
  }
  return 0;
}
