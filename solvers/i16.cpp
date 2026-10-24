#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static const ll HW = 1000000; static const ll MU = 500;
struct Input {
  int D, SPD, S, P, O, E, R, T, U, N, AG;
  vector<string> shiftNames, ageNames;
  ll wAge, wSkill, wCont, wWork, wOpen, wTrans, wDelay, wUns;
  // entities: 0..P-1 patients, P..E-1 occupants
  vector<string> eid; vector<int> gender, age, los;
  vector<vector<int>> work, skillReq;
  vector<int> mand, rel, due, dur, surg, occRoom;
  vector<vector<char>> incompat;
  vector<vector<int>> compatRooms;
  vector<string> uid, tid, rid, nid;
  vector<vector<int>> smax, tav;
  vector<int> cap;
  vector<int> nskill;
  vector<vector<int>> nmax; // [n][s] -1 if not working
  vector<vector<int>> avail; // [s] nurses
  void read(const string& f) {
    ifstream is(f); json j; is >> j;
    D = j["days"]; SPD = j["shift_types"].size(); S = D * SPD;
    for (auto& x : j["shift_types"]) shiftNames.push_back(x);
    for (auto& x : j["age_groups"]) ageNames.push_back(x);
    AG = ageNames.size();
    auto& w = j["weights"];
    wAge = w["room_mixed_age"]; wSkill = w["room_nurse_skill"]; wCont = w["continuity_of_care"];
    wWork = w["nurse_eccessive_workload"]; wOpen = w["open_operating_theater"]; wTrans = w["surgeon_transfer"];
    wDelay = w["patient_delay"]; wUns = w["unscheduled_optional"];
    map<string,int> um, tm, rm, am;
    for (int a = 0; a < AG; a++) am[ageNames[a]] = a;
    U = j["surgeons"].size();
    for (auto& s : j["surgeons"]) { um[s["id"]] = uid.size(); uid.push_back(s["id"]); smax.push_back(s["max_surgery_time"].get<vector<int>>()); }
    T = j["operating_theaters"].size();
    for (auto& s : j["operating_theaters"]) { tm[s["id"]] = tid.size(); tid.push_back(s["id"]); tav.push_back(s["availability"].get<vector<int>>()); }
    R = j["rooms"].size();
    for (auto& s : j["rooms"]) { rm[s["id"]] = rid.size(); rid.push_back(s["id"]); cap.push_back(s["capacity"]); }
    P = j["patients"].size(); O = j["occupants"].size(); E = P + O;
    for (auto& p : j["patients"]) {
      eid.push_back(p["id"]); gender.push_back(p["gender"].get<string>() == "A" ? 0 : 1); age.push_back(am[p["age_group"]]);
      los.push_back(p["length_of_stay"]); work.push_back(p["workload_produced"].get<vector<int>>());
      skillReq.push_back(p["skill_level_required"].get<vector<int>>());
      bool m = p["mandatory"]; mand.push_back(m); rel.push_back(p["surgery_release_day"]);
      due.push_back(m ? min((int)p["surgery_due_day"], D - 1) : D - 1);
      dur.push_back(p["surgery_duration"]); surg.push_back(um[p["surgeon_id"]]);
      vector<char> inc(R, 0);
      if (p.contains("incompatible_room_ids") && !p["incompatible_room_ids"].is_null())
        for (auto& r : p["incompatible_room_ids"]) inc[rm[r]] = 1;
      incompat.push_back(inc);
      vector<int> cr; for (int r = 0; r < R; r++) if (!inc[r]) cr.push_back(r);
      compatRooms.push_back(cr);
      occRoom.push_back(-1);
    }
    for (auto& p : j["occupants"]) {
      eid.push_back(p["id"]); gender.push_back(p["gender"].get<string>() == "A" ? 0 : 1); age.push_back(am[p["age_group"]]);
      los.push_back(p["length_of_stay"]); work.push_back(p["workload_produced"].get<vector<int>>());
      skillReq.push_back(p["skill_level_required"].get<vector<int>>());
      mand.push_back(1); rel.push_back(0); due.push_back(0); dur.push_back(0); surg.push_back(-1);
      incompat.push_back(vector<char>(R, 0)); compatRooms.push_back({});
      occRoom.push_back(rm[p["room_id"]]);
    }
    N = j["nurses"].size();
    nmax.assign(N, vector<int>(S, -1)); avail.assign(S, {});
    for (int n = 0; n < N; n++) {
      auto& x = j["nurses"][n]; nid.push_back(x["id"]); nskill.push_back(x["skill_level"]);
      for (auto& ws : x["working_shifts"]) {
        int sh = -1; for (int k = 0; k < SPD; k++) if (shiftNames[k] == ws["shift"].get<string>()) sh = k;
        int s = (int)ws["day"] * SPD + sh; nmax[n][s] = ws["max_load"]; avail[s].push_back(n);
      }
    }
  }
};
int PEXTRA = getenv("PEXTRA") ? atoi(getenv("PEXTRA")) : 40;
Input in; bool useStrict = !getenv("NOSTRICT");

struct State {
  vector<int> day, room, ot;
  vector<vector<int>> rdCnt, rdA;
  vector<vector<array<int,16>>> rdAge;
  vector<vector<vector<int>>> rdList;
  vector<vector<int>> rsn, nload, otLoad, otCnt, sLoad;
  vector<vector<vector<int>>> sOt;
  vector<vector<int>> pn; vector<int> pdist;
  ll soft = 0, hard = 0; ll hw = HW;
  ll total() const { return soft + hw * hard; }
  // undo log
  struct Op { int type, a, b, c, d; };
  vector<Op> log; bool logging = false;

  void init() {
    int D = in.D, R = in.R;
    day.assign(in.E, -1); room.assign(in.E, -1); ot.assign(in.E, -1);
    rdCnt.assign(R, vector<int>(D, 0)); rdA = rdCnt;
    rdAge.assign(R, vector<array<int,16>>(D)); for (auto& v : rdAge) for (auto& a : v) a.fill(0);
    rdList.assign(R, vector<vector<int>>(D));
    rsn.assign(R, vector<int>(in.S, -1)); nload.assign(in.N, vector<int>(in.S, 0));
    otLoad.assign(in.T, vector<int>(D, 0)); otCnt = otLoad; sLoad.assign(in.U, vector<int>(D, 0));
    sOt.assign(in.U, vector<vector<int>>(D, vector<int>(in.T, 0)));
    pn.assign(in.E, vector<int>(in.N, 0)); pdist.assign(in.E, 0);
    soft = hard = 0;
    for (int p = 0; p < in.P; p++) { if (in.mand[p]) hard += MU; else soft += in.wUns; }
    for (int o = in.P; o < in.E; o++) { day[o] = 0; room[o] = in.occRoom[o]; for (int d = 0; d < min(D, in.los[o]); d++) addRD(o, room[o], d, 1); }
  }
  inline void rdCost(int r, int d, ll& s, ll& h) {
    int c = rdCnt[r][d]; if (c == 0) return;
    if (c > in.cap[r]) h += c - in.cap[r];
    h += min(rdA[r][d], c - rdA[r][d]);
    int mn = -1, mx = -1; for (int g = 0; g < in.AG; g++) if (rdAge[r][d][g]) { if (mn < 0) mn = g; mx = g; }
    s += in.wAge * (mx - mn);
  }
  inline ll nsCost(int n, int s) { int x = nload[n][s] - in.nmax[n][s]; return x > 0 ? in.wWork * x : 0; }
  void addRD(int i, int r, int d, int sign) {
    ll s0 = 0, h0 = 0; rdCost(r, d, s0, h0);
    rdCnt[r][d] += sign; if (in.gender[i] == 0) rdA[r][d] += sign; rdAge[r][d][in.age[i]] += sign;
    if (sign > 0) rdList[r][d].push_back(i);
    else { auto& L = rdList[r][d]; for (size_t k = 0; k < L.size(); k++) if (L[k] == i) { L[k] = L.back(); L.pop_back(); break; } }
    ll s1 = 0, h1 = 0; rdCost(r, d, s1, h1); soft += s1 - s0; hard += h1 - h0;
    for (int s = d * in.SPD; s < (d + 1) * in.SPD; s++) {
      int n = rsn[r][s]; if (n < 0) { hard += sign; continue; }
      int s1i = s - day[i] * in.SPD;
      int req = in.skillReq[i][s1i] - in.nskill[n]; if (req > 0) soft += sign * in.wSkill * req;
      ll b = nsCost(n, s); nload[n][s] += sign * in.work[i][s1i]; soft += nsCost(n, s) - b;
      if (sign > 0) { if (pn[i][n]++ == 0) { pdist[i]++; soft += in.wCont; } }
      else { if (--pn[i][n] == 0) { pdist[i]--; soft -= in.wCont; } }
    }
  }
  inline void otCost(int t, int d, ll& s, ll& h) { if (otCnt[t][d]) s += in.wOpen; int x = otLoad[t][d] - in.tav[t][d]; if (x > 0) h += x; }
  inline void sCost(int u, int d, ll& s, ll& h) { int x = sLoad[u][d] - in.smax[u][d]; if (x > 0) h += x; int c = 0; for (int t = 0; t < in.T; t++) c += sOt[u][d][t] > 0; if (c > 1) s += in.wTrans * (c - 1); }
  void remove(int p) {
    int d = day[p]; if (d < 0) return;
    if (logging) log.push_back({0, p, d, room[p], ot[p]});
    for (int dd = d; dd < min(in.D, d + in.los[p]); dd++) addRD(p, room[p], dd, -1);
    int t = ot[p], u = in.surg[p];
    ll s0 = 0, h0 = 0; otCost(t, d, s0, h0); sCost(u, d, s0, h0);
    otCnt[t][d]--; otLoad[t][d] -= in.dur[p]; sLoad[u][d] -= in.dur[p]; sOt[u][d][t]--;
    ll s1 = 0, h1 = 0; otCost(t, d, s1, h1); sCost(u, d, s1, h1); soft += s1 - s0; hard += h1 - h0;
    soft -= in.wDelay * (d - in.rel[p]);
    if (in.mand[p]) hard += MU; else soft += in.wUns;
    if (in.incompat[p][room[p]] || d < in.rel[p] || d > in.due[p]) hard -= 1;
    day[p] = -1; room[p] = -1; ot[p] = -1;
  }
  void add(int p, int d, int r, int t) {
    if (logging) log.push_back({1, p, 0, 0, 0});
    day[p] = d; room[p] = r; ot[p] = t;
    for (int dd = d; dd < min(in.D, d + in.los[p]); dd++) addRD(p, r, dd, 1);
    int u = in.surg[p];
    ll s0 = 0, h0 = 0; otCost(t, d, s0, h0); sCost(u, d, s0, h0);
    otCnt[t][d]++; otLoad[t][d] += in.dur[p]; sLoad[u][d] += in.dur[p]; sOt[u][d][t]++;
    ll s1 = 0, h1 = 0; otCost(t, d, s1, h1); sCost(u, d, s1, h1); soft += s1 - s0; hard += h1 - h0;
    soft += in.wDelay * (d - in.rel[p]);
    if (in.mand[p]) hard -= MU; else soft -= in.wUns;
    if (in.incompat[p][r] || d < in.rel[p] || d > in.due[p]) hard += 1;
  }
  void setNurse(int r, int s, int n) {
    int old = rsn[r][s]; if (old == n) return;
    if (logging) log.push_back({2, r, s, old, 0});
    int d = s / in.SPD; int w = 0;
    auto& L = rdList[r][d];
    for (int i : L) {
      int s1i = s - day[i] * in.SPD; w += in.work[i][s1i];
      if (old >= 0) { int q = in.skillReq[i][s1i] - in.nskill[old]; if (q > 0) soft -= in.wSkill * q; if (--pn[i][old] == 0) { pdist[i]--; soft -= in.wCont; } }
      else hard--;
      if (n >= 0) { int q = in.skillReq[i][s1i] - in.nskill[n]; if (q > 0) soft += in.wSkill * q; if (pn[i][n]++ == 0) { pdist[i]++; soft += in.wCont; } }
      else hard++;
    }
    if (old >= 0) { ll b = nsCost(old, s); nload[old][s] -= w; soft += nsCost(old, s) - b; }
    if (n >= 0) { ll b = nsCost(n, s); nload[n][s] += w; soft += nsCost(n, s) - b; }
    rsn[r][s] = n;
  }
  void begin() { log.clear(); logging = true; }
  void commit() { logging = false; log.clear(); }
  void rollback() { rollbackTo(0); logging = false; }
  void rollbackTo(size_t m) {
    bool lg = logging; logging = false;
    for (int k = (int)log.size() - 1; k >= (int)m; k--) {
      auto& o = log[k];
      if (o.type == 0) add(o.a, o.b, o.c, o.d);
      else if (o.type == 1) remove(o.a);
      else setNurse(o.a, o.b, o.c);
    }
    log.resize(m); logging = lg;
  }
  void bestRoom(int q) {
    int d = day[q], t = ot[q]; remove(q);
    ll bv = LLONG_MAX; int br = -1;
    for (int r : in.compatRooms[q]) {
      size_t m = log.size(); add(q, d, r, t); ll v = total(); rollbackTo(m);
      if (v < bv) { bv = v; br = r; }
    }
    add(q, d, br, t);
  }
  bool roomBad(int r, int d) { return rdCnt[r][d] > in.cap[r] || (rdA[r][d] > 0 && rdA[r][d] < rdCnt[r][d]); }
  void setPatient(int p, int d, int r, int t) { remove(p); if (d >= 0) add(p, d, r, t); }
  ll fullRecompute() { // for verification
    State c; c.init();
    for (int r = 0; r < in.R; r++) for (int s = 0; s < in.S; s++) c.setNurse(r, s, rsn[r][s]);
    for (int p = 0; p < in.P; p++) if (day[p] >= 0) c.add(p, day[p], room[p], ot[p]);
    return c.total();
  }
};

struct Rng { uint64_t x; Rng(uint64_t s) : x(s * 0x9E3779B97F4A7C15ULL + 12345) {} inline uint64_t next() { x ^= x << 13; x ^= x >> 7; x ^= x << 17; return x; } inline int operator()(int n) { return (int)(next() % (uint64_t)n); } inline double u() { return (next() >> 11) * (1.0 / 9007199254740992.0); } };

chrono::steady_clock::time_point T0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

void greedyInit(State& st, Rng& rng) {
  st.init();
  // nurses: random available
  for (int s = 0; s < in.S; s++) {
    auto& av = in.avail[s]; if (av.empty()) continue;
    for (int r = 0; r < in.R; r++) st.setNurse(r, s, av[rng((int)av.size())]);
  }
  vector<int> order(in.P); iota(order.begin(), order.end(), 0);
  shuffle(order.begin(), order.end(), mt19937(rng.next()));
  stable_sort(order.begin(), order.end(), [&](int a, int b) { if (in.mand[a] != in.mand[b]) return in.mand[a] > in.mand[b]; return in.due[a] - in.rel[a] < in.due[b] - in.rel[b]; });
  for (int p : order) {
    ll best = st.total(); int bd = -1, br = -1, bt = -1;
    for (int d = in.rel[p]; d <= in.due[p]; d++) for (int r : in.compatRooms[p]) for (int t = 0; t < in.T; t++) {
      st.begin(); st.add(p, d, r, t); ll v = st.total(); st.rollback();
      if (v < best) { best = v; bd = d; br = r; bt = t; }
    }
    if (bd >= 0) st.add(p, bd, br, bt);
  }
}

struct Result { ll cost; State st; };

bool better(const State& a, const State& b) { // a better than b
  if (a.hard != b.hard) return a.hard < b.hard;
  return a.soft < b.soft;
}
void runSA(State& st, Rng& rng, double tEnd, double Tstart, double Tfinal, State& best) {
  double tStart = elapsed();
  double T = Tstart; long long it = 0;
  int P = in.P, R = in.R, S = in.S, SPD = in.SPD;
  vector<vector<int>> surgP(in.U); for (int p = 0; p < P; p++) surgP[in.surg[p]].push_back(p);
  vector<int> optSched; for (int p = 0; p < P; p++) if (!in.mand[p]) optSched.push_back(p);
  st.hw = 500; bool strict = st.hard == 0;
  while (true) {
    if ((it & 255) == 0) {
      double e = elapsed(); if (e >= tEnd) break;
      double fr = (e - tStart) / max(1e-9, tEnd - tStart);
      T = Tstart * pow(Tfinal / Tstart, fr);
      if ((it & 8191) == 0) {
        if (st.hard > 0) st.hw = min<ll>(st.hw * 21 / 20 + 1, 20000);
        else st.hw = max<ll>(st.hw * 19 / 20, 100);
      }
    }
    it++;
    ll before = st.total();
    st.begin();
    int mv = rng(100 + PEXTRA); if (mv >= 100) mv -= 100;
    if (mv < 22) {
      int p = rng(P);
      if (st.day[p] >= 0 && !in.mand[p] && rng(10) == 0) st.remove(p);
      else {
        int d = st.day[p], r = st.room[p], t = st.ot[p];
        if (d < 0 || rng(2)) d = in.rel[p] + rng(in.due[p] - in.rel[p] + 1);
        if (r < 0 || rng(2)) r = in.compatRooms[p][rng((int)in.compatRooms[p].size())];
        if (t < 0 || rng(2)) {
          t = rng(in.T);
          if (rng(2)) { int u = in.surg[p]; for (int k = 0; k < in.T; k++) if (st.sOt[u][d][k] > 0 && k != st.ot[p]) { t = k; break; } }
        }
        if (d == st.day[p] && r == st.room[p] && t == st.ot[p]) { st.commit(); continue; }
        st.setPatient(p, d, r, t);
      }
    } else if (mv < 22 + 14) {
      int p = rng(P);
      if (st.day[p] < 0) {
        if (in.mand[p] || optSched.empty()) { st.commit(); continue; }
        // replace a scheduled optional
        int q = optSched[rng((int)optSched.size())];
        if (st.day[q] < 0 || in.incompat[p][st.room[q]]) { st.commit(); continue; }
        int d = st.day[q] + rng(3) - 1; d = max(d, in.rel[p]); d = min(d, in.due[p]);
        int r = st.room[q], t = st.ot[q];
        int u = in.surg[p]; for (int k = 0; k < in.T; k++) if (st.sOt[u][d][k] > 0) { t = k; break; }
        st.remove(q); st.add(p, d, r, t);
      } else {
        int d = st.day[p] + (rng(2) ? 1 : -1);
        if (d < in.rel[p] || d > in.due[p]) { st.commit(); continue; }
        int t = st.ot[p];
        if (rng(2)) { int u = in.surg[p]; for (int k = 0; k < in.T; k++) if (st.sOt[u][d][k] > 0) { t = k; break; } }
        st.setPatient(p, d, st.room[p], t);
      }
    } else if (mv < 36) {
      // insert/move with repair
      int p = rng(P);
      int d = in.rel[p] + rng(in.due[p] - in.rel[p] + 1);
      int r = in.compatRooms[p][rng((int)in.compatRooms[p].size())];
      int u = in.surg[p], t = rng(in.T);
      for (int k = 0; k < in.T; k++) if (st.sOt[u][d][k] > 0) { t = k; break; }
      st.setPatient(p, d, r, t);
      int reloc = 0;
      for (int dd = d; dd < min(in.D, d + in.los[p]) && reloc < 4; dd++) {
        int guard = 0;
        while (st.roomBad(r, dd) && guard++ < 3) {
          auto& L = st.rdList[r][dd]; int q = -1;
          for (int x : L) if (x != p && x < P && (in.gender[x] != in.gender[p] || q < 0)) q = x;
          if (q < 0) break;
          st.bestRoom(q); reloc++;
        }
      }
    } else if (mv < 39) {
      // same-surgeon day swap
      int p1 = rng(P); if (st.day[p1] < 0) { st.commit(); continue; }
      int u = in.surg[p1]; auto& L = surgP[u]; int p2 = L[rng((int)L.size())];
      if (p2 == p1) { st.commit(); continue; }
      int d1 = st.day[p1], t1 = st.ot[p1], r1 = st.room[p1];
      if (st.day[p2] < 0) {
        if (in.mand[p1] || in.rel[p2] > d1 || in.due[p2] < d1) { st.commit(); continue; }
        int r2 = in.incompat[p2][r1] ? in.compatRooms[p2][rng((int)in.compatRooms[p2].size())] : r1;
        st.remove(p1); st.add(p2, d1, r2, t1);
      } else {
        int d2 = st.day[p2], t2 = st.ot[p2], r2 = st.room[p2];
        if (d1 == d2 || in.rel[p1] > d2 || in.due[p1] < d2 || in.rel[p2] > d1 || in.due[p2] < d1) { st.commit(); continue; }
        st.remove(p1); st.remove(p2);
        if (rng(2)) { st.add(p1, d2, r1, t2); st.add(p2, d1, r2, t1); }
        else { st.add(p1, d2, r2, t2); st.add(p2, d1, r1, t1); }
      }
    } else if (mv < 45) {
      int p1 = rng(P), p2 = rng(P);
      if (st.day[p1] < 0 || st.day[p2] < 0 || st.room[p1] == st.room[p2]) { st.commit(); continue; }
      int r1 = st.room[p1], r2 = st.room[p2];
      if (in.incompat[p1][r2] || in.incompat[p2][r1]) { st.commit(); continue; }
      int d1 = st.day[p1], t1 = st.ot[p1], d2 = st.day[p2], t2 = st.ot[p2];
      st.remove(p1); st.remove(p2);
      if (rng(3) == 0 && d2 >= in.rel[p1] && d2 <= in.due[p1] && d1 >= in.rel[p2] && d1 <= in.due[p2]) { st.add(p1, d2, r2, t2); st.add(p2, d1, r1, t1); }
      else { st.add(p1, d1, r2, t1); st.add(p2, d2, r1, t2); }
    } else if (mv < 75) {
      int r = rng(R), s = rng(S);
      for (int k = 0; k < 5 && st.rdCnt[r][s / SPD] == 0; k++) { r = rng(R); s = rng(S); }
      auto& av = in.avail[s]; if (av.size() < 2) { st.commit(); continue; }
      int n = av[rng((int)av.size())]; if (n == st.rsn[r][s]) { st.commit(); continue; }
      st.setNurse(r, s, n);
    } else if (mv < 88) {
      int s = rng(S), r1 = rng(R), r2 = rng(R);
      int n1 = st.rsn[r1][s], n2 = st.rsn[r2][s];
      if (n1 == n2) { st.commit(); continue; }
      st.setNurse(r1, s, n2); st.setNurse(r2, s, n1);
    } else {
      // block: assign nurse n to room r over consecutive shifts
      int r = rng(R), s = rng(S);
      for (int k = 0; k < 5 && st.rdCnt[r][s / SPD] == 0; k++) { r = rng(R); s = rng(S); }
      auto& av = in.avail[s]; if (av.empty()) { st.commit(); continue; }
      int n = av[rng((int)av.size())];
      int len = 2 + rng(8);
      bool any = false;
      if (rng(2)) { // same shift type over days
        for (int k = 0; k < len && s + k * SPD < S; k++) { int ss = s + k * SPD; if (in.nmax[n][ss] >= 0 && st.rsn[r][ss] != n) { st.setNurse(r, ss, n); any = true; } }
      } else {
        for (int k = 0; k < len && s + k < S; k++) { int ss = s + k; if (in.nmax[n][ss] >= 0 && st.rsn[r][ss] != n) { st.setNurse(r, ss, n); any = true; } }
      }
      if (!any) { st.commit(); continue; }
    }
    if (strict && st.hard > 0) { st.rollback(); continue; }
    ll delta = st.total() - before;
    if (delta <= 0 || rng.u() < exp(-delta / T)) {
      st.commit();
      if (st.hard == 0 && useStrict) strict = true;
      if (st.hard <= best.hard && better(st, best)) best = st;
    } else st.rollback();
  }
  fprintf(stderr, "it %lld final soft %lld hard %lld hw %lld best %lld/%lld\n", it, st.soft, st.hard, st.hw, best.soft, best.hard);
}

void writeSol(const State& st, const string& f) {
  json j; j["patients"] = json::array();
  for (int p = 0; p < in.P; p++) {
    json x; x["id"] = in.eid[p];
    if (st.day[p] < 0) x["admission_day"] = "none";
    else { x["admission_day"] = st.day[p]; x["room"] = in.rid[st.room[p]]; x["operating_theater"] = in.tid[st.ot[p]]; }
    j["patients"].push_back(x);
  }
  j["nurses"] = json::array();
  for (int n = 0; n < in.N; n++) {
    json x; x["id"] = in.nid[n]; x["assignments"] = json::array();
    for (int s = 0; s < in.S; s++) {
      if (in.nmax[n][s] < 0) continue;
      vector<string> rs; for (int r = 0; r < in.R; r++) if (st.rsn[r][s] == n) rs.push_back(in.rid[r]);
      if (rs.empty()) continue;
      json a; a["day"] = s / in.SPD; a["shift"] = in.shiftNames[s % in.SPD]; a["rooms"] = rs; x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  ofstream os(f); os << j.dump(1) << endl;
}

int main(int argc, char** argv) {
  T0 = chrono::steady_clock::now();
  if (argc < 4) { fprintf(stderr, "usage: %s inst sol time [seed]\n", argv[0]); return 1; }
  string inst = argv[1], solf = argv[2]; double tl = atof(argv[3]); uint64_t seed = argc > 4 ? atoll(argv[4]) : 1;
  in.read(inst);
  double tEnd = min(tl - 1.5, tl * 0.97); if (tEnd < 0.5) tEnd = tl * 0.8;
  int NT = 4;
  vector<State> bests(NT);
  vector<thread> th;
  mutex mx;
  int cycles = getenv("CYC") ? atoi(getenv("CYC")) : (tEnd > 200 ? 4 : 2);
  State gbest; bool have = false;
  for (int k = 0; k < NT; k++) th.emplace_back([&, k]() {
    Rng rng(seed * 1000 + k * 7919 + 1);
    State st; greedyInit(st, rng);
    State best = st;
    double Ts = getenv("TS") ? atof(getenv("TS")) : 300.0, Tf = getenv("TF") ? atof(getenv("TF")) : 0.3;
    double t0 = elapsed();
    for (int c = 0; c < cycles; c++) {
      double ce = t0 + (tEnd - t0) * (c + 1) / cycles;
      runSA(st, rng, ce, c == 0 ? Ts : Ts / 3, Tf, best);
      {
        lock_guard<mutex> lk(mx);
        if (!have || better(best, gbest)) { gbest = best; have = true; }
        if (c + 1 < cycles && (k % 2 == 0)) { st = gbest; best = gbest; }
        else st = best;
      }
    }
    bests[k] = best;
  });
  for (auto& t : th) t.join();
  int bi = 0; for (int k = 1; k < NT; k++) if (bests[k].total() < bests[bi].total()) bi = k;
  ll chk = bests[bi].fullRecompute();
  fprintf(stderr, "best total %lld (soft %lld hard %lld) recompute %lld time %.1f\n", bests[bi].total(), bests[bi].soft, bests[bi].hard, chk, elapsed());
  writeSol(bests[bi], solf);
  return 0;
}
