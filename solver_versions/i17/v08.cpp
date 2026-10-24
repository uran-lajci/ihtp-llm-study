// IHTP solver: greedy construction + parallel simulated annealing with incremental evaluation
#include <bits/stdc++.h>
#include <barrier>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
using Clock = chrono::steady_clock;

struct Inst {
  int D, S = 3, NS, A, P, O, NP, R, T, SG, N;
  int wAge, wSkill, wCont, wWork, wOpen, wTrans, wDelay, wUnsch;
  vector<string> pid, rid, tid, nid, shiftNames;
  vector<int> gender, age, los, rel, last, mand, surgeon, dur, fixRoom;
  vector<vector<int>> work, skill;   // per person, per relative shift
  vector<vector<char>> incompat;     // per patient per room
  vector<int> cap;
  vector<vector<int>> otAvail, sgMax; // [t][d], [s][d]
  vector<int> nskill;
  vector<vector<int>> nmax;          // [n][s] -1 if not working
  vector<vector<int>> working;       // [s] -> nurses
  vector<vector<int>> compatRooms;   // per patient
  vector<vector<int>> bySurgeon;
};
Inst I;

void readInst(const string& fn) {
  ifstream f(fn); json j; f >> j;
  I.D = j["days"]; I.S = j["shift_types"].size(); I.NS = I.D * I.S;
  for (auto& s : j["shift_types"]) I.shiftNames.push_back(s);
  vector<string> ages; for (auto& a : j["age_groups"]) ages.push_back(a);
  I.A = ages.size();
  auto& w = j["weights"];
  I.wAge = w["room_mixed_age"]; I.wSkill = w["room_nurse_skill"]; I.wCont = w["continuity_of_care"];
  I.wWork = w["nurse_eccessive_workload"]; I.wOpen = w["open_operating_theater"]; I.wTrans = w["surgeon_transfer"];
  I.wDelay = w["patient_delay"]; I.wUnsch = w["unscheduled_optional"];
  map<string,int> rmap, smap, tmap;
  I.R = j["rooms"].size();
  for (int r = 0; r < I.R; r++) { I.rid.push_back(j["rooms"][r]["id"]); I.cap.push_back(j["rooms"][r]["capacity"]); rmap[I.rid[r]] = r; }
  I.T = j["operating_theaters"].size();
  for (int t = 0; t < I.T; t++) { I.tid.push_back(j["operating_theaters"][t]["id"]); I.otAvail.push_back(j["operating_theaters"][t]["availability"].get<vector<int>>()); }
  I.SG = j["surgeons"].size();
  for (int s = 0; s < I.SG; s++) { smap[j["surgeons"][s]["id"]] = s; I.sgMax.push_back(j["surgeons"][s]["max_surgery_time"].get<vector<int>>()); }
  auto agei = [&](const string& a) { return int(find(ages.begin(), ages.end(), a) - ages.begin()); };
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.NP = I.P + I.O;
  for (int p = 0; p < I.P; p++) {
    auto& q = j["patients"][p];
    I.pid.push_back(q["id"]); I.mand.push_back(q["mandatory"].get<bool>());
    I.gender.push_back(q["gender"] == "A" ? 0 : 1); I.age.push_back(agei(q["age_group"]));
    I.los.push_back(q["length_of_stay"]); I.rel.push_back(q["surgery_release_day"]);
    I.last.push_back(I.mand[p] ? int(q["surgery_due_day"]) : I.D - 1);
    I.surgeon.push_back(smap[q["surgeon_id"]]); I.dur.push_back(q["surgery_duration"]);
    I.work.push_back(q["workload_produced"].get<vector<int>>()); I.skill.push_back(q["skill_level_required"].get<vector<int>>());
    vector<char> inc(I.R, 0); for (auto& x : q["incompatible_room_ids"]) inc[rmap[x]] = 1;
    I.incompat.push_back(inc); I.fixRoom.push_back(-1);
    vector<int> cr; for (int r = 0; r < I.R; r++) if (!inc[r]) cr.push_back(r);
    I.compatRooms.push_back(cr);
  }
  for (int o = 0; o < I.O; o++) {
    auto& q = j["occupants"][o];
    I.pid.push_back(q["id"]); I.mand.push_back(1);
    I.gender.push_back(q["gender"] == "A" ? 0 : 1); I.age.push_back(agei(q["age_group"]));
    I.los.push_back(q["length_of_stay"]); I.rel.push_back(0); I.last.push_back(0);
    I.surgeon.push_back(-1); I.dur.push_back(0);
    I.work.push_back(q["workload_produced"].get<vector<int>>()); I.skill.push_back(q["skill_level_required"].get<vector<int>>());
    I.incompat.push_back(vector<char>(I.R, 0)); I.fixRoom.push_back(rmap[q["room_id"]]);
    I.compatRooms.push_back({});
  }
  I.bySurgeon.assign(I.SG, {});
  for (int p = 0; p < I.P; p++) I.bySurgeon[I.surgeon[p]].push_back(p);
  I.N = j["nurses"].size();
  I.nmax.assign(I.N, vector<int>(I.NS, -1)); I.working.assign(I.NS, {});
  for (int n = 0; n < I.N; n++) {
    auto& q = j["nurses"][n];
    I.nid.push_back(q["id"]); I.nskill.push_back(q["skill_level"]);
    for (auto& ws : q["working_shifts"]) {
      int sh = find(I.shiftNames.begin(), I.shiftNames.end(), ws["shift"].get<string>()) - I.shiftNames.begin();
      int s = int(ws["day"]) * I.S + sh;
      I.nmax[n][s] = ws["max_load"];
      I.working[s].push_back(n);
    }
  }
}

const long long W_MAND = 200000;

struct State {
  vector<int> adm, room, ot;
  vector<int> rdCnt, rdA, rdB, rdAge; // [r*D+d], age [(r*D+d)*A+a]
  vector<vector<int>> rdList;
  vector<int> rn;     // [r*NS+s]
  vector<int> load;   // [n*NS+s]
  vector<int> pn;     // [p*N+n]
  vector<int> otLoad, otCnt; // [t*D+d]
  vector<int> sgLoad; // [s*D+d]
  vector<int> sgOt;   // [(s*D+d)*T+t]
  vector<int> sgOtNum;
  long long soft = 0, hard = 0;
  mt19937_64 rng;

  int rnd(int n) { return (int)(rng() % (unsigned long long)n); }
  double urand() { return (rng() >> 11) * (1.0 / 9007199254740992.0); }

  long long rdHard(int i, int r) const { return max(0, rdCnt[i] - I.cap[r]) + min(rdA[i], rdB[i]); }
  long long rdSoft(int i) const {
    if (rdCnt[i] == 0) return 0;
    int mn = -1, mx = -1;
    for (int a = 0; a < I.A; a++) if (rdAge[i * I.A + a]) { if (mn < 0) mn = a; mx = a; }
    return (long long)I.wAge * (mx - mn);
  }
  long long nwCost(int n, int s, int l) const { return (long long)I.wWork * max(0, l - I.nmax[n][s]); }

  void init(uint64_t seed) { rng.seed(seed); reset(nullptr); }
  void reset(const vector<int>* rnv) {
    adm.assign(I.NP, -1); room.assign(I.NP, -1); ot.assign(I.NP, -1);
    rdCnt.assign(I.R * I.D, 0); rdA = rdCnt; rdB = rdCnt; rdAge.assign(I.R * I.D * I.A, 0); rdList.assign(I.R * I.D, {});
    rn.assign(I.R * I.NS, -1); load.assign(I.N * I.NS, 0); pn.assign(I.NP * I.N, 0);
    otLoad.assign(I.T * I.D, 0); otCnt = otLoad; sgLoad.assign(I.SG * I.D, 0);
    sgOt.assign(I.SG * I.D * I.T, 0); sgOtNum.assign(I.SG * I.D, 0);
    soft = hard = 0;
    if (rnv) rn = *rnv;
    else for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) rn[r * I.NS + s] = I.working[s][rnd(I.working[s].size())];
    for (int p = 0; p < I.P; p++) soft += I.mand[p] ? W_MAND : I.wUnsch;
    for (int o = I.P; o < I.NP; o++) add(o, 0, I.fixRoom[o], -1);
  }

  void add(int p, int d0, int r, int t) {
    adm[p] = d0; room[p] = r; ot[p] = t;
    if (p < I.P) {
      soft -= I.mand[p] ? W_MAND : I.wUnsch;
      soft += (long long)I.wDelay * (d0 - I.rel[p]);
    }
    int dend = min(I.D, d0 + I.los[p]);
    for (int d = d0; d < dend; d++) {
      int i = r * I.D + d;
      hard -= rdHard(i, r); soft -= rdSoft(i);
      rdCnt[i]++; (I.gender[p] ? rdB[i] : rdA[i])++; rdAge[i * I.A + I.age[p]]++;
      rdList[i].push_back(p);
      hard += rdHard(i, r); soft += rdSoft(i);
      for (int sh = 0; sh < I.S; sh++) {
        int s = d * I.S + sh, rs = s - d0 * I.S;
        int n = rn[r * I.NS + s];
        int& L = load[n * I.NS + s];
        soft -= nwCost(n, s, L); L += I.work[p][rs]; soft += nwCost(n, s, L);
        soft += (long long)I.wSkill * max(0, I.skill[p][rs] - I.nskill[n]);
        if (pn[p * I.N + n]++ == 0) soft += I.wCont;
      }
    }
    if (t >= 0) {
      int i = t * I.D + d0;
      hard -= max(0, otLoad[i] - I.otAvail[t][d0]);
      if (otCnt[i]++ == 0) soft += I.wOpen;
      otLoad[i] += I.dur[p];
      hard += max(0, otLoad[i] - I.otAvail[t][d0]);
      int sg = I.surgeon[p], j = sg * I.D + d0;
      hard -= max(0, sgLoad[j] - I.sgMax[sg][d0]);
      sgLoad[j] += I.dur[p];
      hard += max(0, sgLoad[j] - I.sgMax[sg][d0]);
      if (sgOt[j * I.T + t]++ == 0) { if (sgOtNum[j] >= 1) soft += I.wTrans; sgOtNum[j]++; }
    }
  }
  void remove(int p) {
    int d0 = adm[p], r = room[p], t = ot[p];
    if (p < I.P) {
      soft += I.mand[p] ? W_MAND : I.wUnsch;
      soft -= (long long)I.wDelay * (d0 - I.rel[p]);
    }
    int dend = min(I.D, d0 + I.los[p]);
    for (int d = d0; d < dend; d++) {
      int i = r * I.D + d;
      hard -= rdHard(i, r); soft -= rdSoft(i);
      rdCnt[i]--; (I.gender[p] ? rdB[i] : rdA[i])--; rdAge[i * I.A + I.age[p]]--;
      auto& v = rdList[i];
      for (size_t k = 0; k < v.size(); k++) if (v[k] == p) { v[k] = v.back(); v.pop_back(); break; }
      hard += rdHard(i, r); soft += rdSoft(i);
      for (int sh = 0; sh < I.S; sh++) {
        int s = d * I.S + sh, rs = s - d0 * I.S;
        int n = rn[r * I.NS + s];
        int& L = load[n * I.NS + s];
        soft -= nwCost(n, s, L); L -= I.work[p][rs]; soft += nwCost(n, s, L);
        soft -= (long long)I.wSkill * max(0, I.skill[p][rs] - I.nskill[n]);
        if (--pn[p * I.N + n] == 0) soft -= I.wCont;
      }
    }
    if (t >= 0) {
      int i = t * I.D + d0;
      hard -= max(0, otLoad[i] - I.otAvail[t][d0]);
      if (--otCnt[i] == 0) soft -= I.wOpen;
      otLoad[i] -= I.dur[p];
      hard += max(0, otLoad[i] - I.otAvail[t][d0]);
      int sg = I.surgeon[p], j = sg * I.D + d0;
      hard -= max(0, sgLoad[j] - I.sgMax[sg][d0]);
      sgLoad[j] -= I.dur[p];
      hard += max(0, sgLoad[j] - I.sgMax[sg][d0]);
      if (--sgOt[j * I.T + t] == 0) { sgOtNum[j]--; if (sgOtNum[j] >= 1) soft -= I.wTrans; }
    }
    adm[p] = -1; room[p] = -1; ot[p] = -1;
  }
  void setNurse(int r, int s, int n2) {
    int n1 = rn[r * I.NS + s];
    if (n1 == n2) return;
    int d = s / I.S;
    int i = r * I.D + d;
    int dl = 0;
    for (int p : rdList[i]) {
      int rs = s - adm[p] * I.S;
      int sk = I.skill[p][rs];
      dl += I.work[p][rs];
      soft += (long long)I.wSkill * (max(0, sk - I.nskill[n2]) - max(0, sk - I.nskill[n1]));
      if (--pn[p * I.N + n1] == 0) soft -= I.wCont;
      if (pn[p * I.N + n2]++ == 0) soft += I.wCont;
    }
    if (dl) {
      int& L1 = load[n1 * I.NS + s];
      soft -= nwCost(n1, s, L1); L1 -= dl; soft += nwCost(n1, s, L1);
      int& L2 = load[n2 * I.NS + s];
      soft -= nwCost(n2, s, L2); L2 += dl; soft += nwCost(n2, s, L2);
    }
    rn[r * I.NS + s] = n2;
  }
  int pickDay(int p) {
    int sg = I.surgeon[p];
    int nc = 0, chosen = -1;
    for (int d = I.rel[p]; d <= I.last[p]; d++) {
      if (d == adm[p]) continue;
      if (sgLoad[sg * I.D + d] + I.dur[p] <= I.sgMax[sg][d]) { nc++; if (rnd(nc) == 0) chosen = d; }
    }
    if (chosen < 0) chosen = I.rel[p] + rnd(I.last[p] - I.rel[p] + 1);
    return chosen;
  }
  int pickOT(int p, int d) {
    if (I.T > 64 || rnd(3) == 0) return rnd(I.T);
    int sg = I.surgeon[p], j = sg * I.D + d;
    int cand[64], nc = 0;
    for (int t = 0; t < I.T; t++) if (sgOt[j * I.T + t] > 0) cand[nc++] = t;
    if (nc && rnd(4)) return cand[rnd(nc)];
    nc = 0;
    for (int t = 0; t < I.T; t++) if (otCnt[t * I.D + d] > 0) cand[nc++] = t;
    if (nc) return cand[rnd(nc)];
    return rnd(I.T);
  }
  long long total() const { return hard * 1000000LL + soft; }
  long long pen(long long hw) const { return hard * hw + soft; }
};

struct Sol { vector<int> adm, room, ot, rn; long long cost = LLONG_MAX; };

void loadSol(State& st, const Sol& so) {
  st.reset(&so.rn);
  for (int p = 0; p < I.P; p++) if (so.adm[p] >= 0) st.add(p, so.adm[p], so.room[p], so.ot[p]);
}
int NT = 4, NEPOCH = 8;
vector<Sol> epochBest;
barrier<>* syncBar = nullptr;

Sol snapshot(const State& st) { Sol s; s.adm = st.adm; s.room = st.room; s.ot = st.ot; s.rn = st.rn; s.cost = st.total(); return s; }

void greedyInsert(State& st, int p, bool force) {
  long long best = LLONG_MAX; int bd = -1, br = -1, bt = -1;
  long long base = st.total();
  for (int d = I.rel[p]; d <= I.last[p]; d++)
    for (int r : I.compatRooms[p])
      for (int t = 0; t < I.T; t++) {
        if (I.otAvail[t][d] == 0) continue;
        st.add(p, d, r, t);
        long long c = st.total();
        if (st.hard == 0 && c < best) { best = c; bd = d; br = r; bt = t; }
        st.remove(p);
      }
  if (bd >= 0 && (force || best < base)) st.add(p, bd, br, bt);
}

double timeLimit;
Clock::time_point t0;
double elapsed() { return chrono::duration<double>(Clock::now() - t0).count(); }

Sol runSA(uint64_t seed, double endTime, int tid) {
  State st; st.init(seed);
  // greedy construction: mandatory by due date, then optional
  vector<int> order(I.P); iota(order.begin(), order.end(), 0);
  shuffle(order.begin(), order.end(), st.rng);
  stable_sort(order.begin(), order.end(), [](int a, int b) {
    if (I.mand[a] != I.mand[b]) return I.mand[a] > I.mand[b];
    if (I.mand[a]) return I.last[a] < I.last[b];
    return false; });
  for (int p : order) greedyInsert(st, p, I.mand[p]);
  // greedy nurse: for each room-shift with patients, best nurse
  for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) {
    if (st.rdCnt[r * I.D + s / I.S] == 0) continue;
    long long best = st.total(); int bn = st.rn[r * I.NS + s];
    for (int n : I.working[s]) { st.setNurse(r, s, n); if (st.total() < best) { best = st.total(); bn = n; } }
    st.setNurse(r, s, bn);
  }
  Sol best = snapshot(st);
  if (tid == 0) fprintf(stderr, "init hard=%lld soft=%lld t=%.1f\n", st.hard, st.soft, elapsed());
  double start = elapsed();
  double T0 = getenv("T0") ? atof(getenv("T0")) : 20, T1 = getenv("T1") ? atof(getenv("T1")) : 0.7, T = T0;
  long long it = 0;
  long long HW = getenv("HW") ? atoll(getenv("HW")) : 300;
  vector<int> sched; // not maintained; pick random patients
  vector<pair<int,int>> oldN; oldN.reserve(32);
  int epoch = 1;
  int EJ = getenv("EJ") ? atoi(getenv("EJ")) : 3;
  int nursePct = getenv("NP") ? atoi(getenv("NP")) : 50;
  while (true) {
    if ((it & 1023) == 0) {
      double el = elapsed();
      if (el >= endTime) { syncBar->arrive_and_drop(); break; }
      if (epoch < NEPOCH && el >= endTime * epoch / NEPOCH) {
        epoch++;
        epochBest[tid] = best;
        syncBar->arrive_and_wait();
        int g = 0; for (int k = 1; k < NT; k++) if (epochBest[k].cost < epochBest[g].cost) g = k;
        Sol gb = epochBest[g];
        syncBar->arrive_and_wait();
        if (gb.cost < best.cost || st.total() > best.cost + 2 * T) { best = gb; loadSol(st, best); }
        if (tid == 0) fprintf(stderr, "epoch %d t=%.1f best=%lld T=%.2f\n", epoch, el, best.cost, T);
      }
      double frac = (el - start) / max(1e-9, endTime - start);
      T = T0 * pow(T1 / T0, frac);
    }
    it++;
    long long before = HW ? st.pen(HW) : st.total();
    int mv = st.rnd(100) < nursePct ? 999 : st.rnd(66 + EJ);
    if (mv < 45) {
      int p = st.rnd(I.P);
      int od = st.adm[p], orr = st.room[p], ot = st.ot[p];
      if (od < 0) {
        int d = st.rnd(2) ? st.pickDay(p) : I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1);
        auto& cr = I.compatRooms[p]; int r = cr[st.rnd(cr.size())];
        int t = st.pickOT(p, d);
        if (I.otAvail[t][d] == 0) continue;
        st.add(p, d, r, t);
      } else {
        int k = st.rnd(10);
        if (k == 0 && !I.mand[p]) { st.remove(p); }
        else {
          int d = od, r = orr, t = ot;
          if (k == 8 && st.rnd(2)) { d = st.pickDay(p); auto& cr = I.compatRooms[p]; r = cr[st.rnd(cr.size())]; t = st.pickOT(p, d); }
          else if (k <= 3) { auto& cr = I.compatRooms[p]; r = cr[st.rnd(cr.size())]; }
          else if (k <= 5) { t = st.rnd(I.T); }
          else if (k <= 7) { int dd = st.rnd(2) ? 1 : -1; d = od + dd; if (st.rnd(3) == 0) d = I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1); }
          else { d = I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1); auto& cr = I.compatRooms[p]; r = cr[st.rnd(cr.size())]; t = st.pickOT(p, d); }
          if (d != od && k >= 6 && k <= 7 && d >= 0 && d < I.D && st.rnd(2)) t = st.pickOT(p, d);
          if (d < I.rel[p] || d > I.last[p] || (d == od && r == orr && t == ot) || I.otAvail[t][d] == 0) continue;
          st.remove(p); st.add(p, d, r, t);
        }
      }
      long long delta = (HW ? st.pen(HW) : st.total()) - before;
      if ((HW == 0 && st.hard > 0) || (delta > 0 && st.urand() >= exp(-delta / T))) {
        if (st.adm[p] >= 0) st.remove(p);
        if (od >= 0) st.add(p, od, orr, ot);
      }
    } else if (mv < 55) {
      // swap room of two scheduled patients
      int p = st.rnd(I.P); if (st.adm[p] < 0) continue;
      int r2 = st.rnd(I.R); int i = r2 * I.D + st.adm[p];
      if (st.rdList[i].empty()) continue;
      int q = st.rdList[i][st.rnd(st.rdList[i].size())];
      if (q >= I.P || q == p) continue;
      int r1 = st.room[p];
      if (r1 == r2 || I.incompat[p][r2] || I.incompat[q][r1]) continue;
      int dp = st.adm[p], tp = st.ot[p], dq = st.adm[q], tq = st.ot[q];
      st.remove(p); st.remove(q); st.add(p, dp, r2, tp); st.add(q, dq, r1, tq);
      long long delta = (HW ? st.pen(HW) : st.total()) - before;
      if ((HW == 0 && st.hard > 0) || (delta > 0 && st.urand() >= exp(-delta / T))) {
        st.remove(p); st.remove(q); st.add(p, dp, r1, tp); st.add(q, dq, r2, tq);
      }
    } else if (mv < 63) {
      // swap assignments of two patients of same surgeon
      int p = st.rnd(I.P); if (st.adm[p] < 0) continue;
      auto& bs = I.bySurgeon[I.surgeon[p]];
      int q = bs[st.rnd(bs.size())];
      if (q == p || st.adm[q] < 0) continue;
      int dp = st.adm[p], rp = st.room[p], tp = st.ot[p], dq = st.adm[q], rq = st.room[q], tq = st.ot[q];
      if (dp == dq) continue;
      if (dq < I.rel[p] || dq > I.last[p] || dp < I.rel[q] || dp > I.last[q]) continue;
      int np_r = rp, nq_r = rq;
      if (st.rnd(2)) { np_r = rq; nq_r = rp; }
      if (I.incompat[p][np_r] || I.incompat[q][nq_r]) continue;
      st.remove(p); st.remove(q); st.add(p, dq, np_r, tq); st.add(q, dp, nq_r, tp);
      long long delta = (HW ? st.pen(HW) : st.total()) - before;
      if ((HW == 0 && st.hard > 0) || (delta > 0 && st.urand() >= exp(-delta / T))) {
        st.remove(p); st.remove(q); st.add(p, dp, rp, tp); st.add(q, dq, rq, tq);
      }
    } else if (mv < 63 + EJ) {
      // ejection: p takes day d from q (same surgeon), q moves to another day
      int p = st.rnd(I.P);
      int d = I.rel[p] + st.rnd(I.last[p] - I.rel[p] + 1);
      if (d == st.adm[p]) continue;
      auto& bs = I.bySurgeon[I.surgeon[p]];
      int cq[512], nq = 0;
      for (int q : bs) if (st.adm[q] == d && nq < 512) cq[nq++] = q;
      if (!nq) continue;
      int q = cq[st.rnd(nq)];
      int dp = st.adm[p], rp = st.room[p], tp = st.ot[p], dq = st.adm[q], rq = st.room[q], tq = st.ot[q];
      if (dp >= 0) st.remove(p);
      st.remove(q);
      int ndq = st.pickDay(q);
      int nrq = (st.rnd(2) || I.incompat[q][rq]) ? I.compatRooms[q][st.rnd(I.compatRooms[q].size())] : rq;
      int nrp = (dp >= 0 && st.rnd(2)) ? rp : (st.rnd(2) && !I.incompat[p][rq] ? rq : I.compatRooms[p][st.rnd(I.compatRooms[p].size())]);
      bool unq = (!I.mand[q] && st.rnd(4) == 0) || ndq == dq;
      int ntq = st.pickOT(q, ndq);
      if (!unq && I.otAvail[ntq][ndq] == 0) unq = !I.mand[q];
      if (!unq && I.otAvail[ntq][ndq] == 0) { st.add(q, dq, rq, tq); if (dp >= 0) st.add(p, dp, rp, tp); continue; }
      if (ndq == dq && I.mand[q]) { st.add(q, dq, rq, tq); if (dp >= 0) st.add(p, dp, rp, tp); continue; }
      if (!unq) st.add(q, ndq, nrq, ntq);
      st.add(p, d, nrp, tq);
      long long delta = (HW ? st.pen(HW) : st.total()) - before;
      if ((HW == 0 && st.hard > 0) || (delta > 0 && st.urand() >= exp(-delta / T))) {
        st.remove(p); if (st.adm[q] >= 0) st.remove(q);
        st.add(q, dq, rq, tq); if (dp >= 0) st.add(p, dp, rp, tp);
      }
    } else if (mv < 66 + EJ) {
      // swap: unschedule one optional, schedule another / swap days of two patients same surgeon
      int p = st.rnd(I.P); if (st.adm[p] < 0) continue;
      if (I.mand[p]) continue;
      int q = st.rnd(2) ? st.rnd(I.P) : I.bySurgeon[I.surgeon[p]][st.rnd(I.bySurgeon[I.surgeon[p]].size())];
      if (q == p || st.adm[q] >= 0) continue;
      int dp = st.adm[p], rp = st.room[p], tp = st.ot[p];
      int d = max(I.rel[q], min(I.last[q], dp));
      if (I.incompat[q][rp]) continue;
      st.remove(p); st.add(q, d, rp, tp);
      long long delta = (HW ? st.pen(HW) : st.total()) - before;
      if ((HW == 0 && st.hard > 0) || (delta > 0 && st.urand() >= exp(-delta / T))) {
        st.remove(q); st.add(p, dp, rp, tp);
      }
    } else {
      if (st.rnd(4) == 0) {
        int r1 = st.rnd(I.R), r2 = st.rnd(I.R), s = st.rnd(I.NS);
        if (r1 == r2 || (st.rdCnt[r1 * I.D + s / I.S] == 0 && st.rdCnt[r2 * I.D + s / I.S] == 0)) continue;
        int n1 = st.rn[r1 * I.NS + s], n2 = st.rn[r2 * I.NS + s];
        if (n1 == n2) continue;
        st.setNurse(r1, s, n2); st.setNurse(r2, s, n1);
        long long delta = (HW ? st.pen(HW) : st.total()) - before;
        if (delta > 0 && st.urand() >= exp(-delta / T)) { st.setNurse(r1, s, n1); st.setNurse(r2, s, n2); }
        if (st.hard == 0 && st.total() < best.cost) best = snapshot(st);
        continue;
      }
      // nurse move: block of same-shift-type over L days
      int r, s, n;
      if (st.rnd(2)) {
        int p = st.rnd(I.NP); if (st.adm[p] < 0) continue;
        int d0 = st.adm[p], dend = min(I.D, d0 + I.los[p]);
        int ns = (dend - d0) * I.S;
        r = st.room[p];
        s = d0 * I.S + st.rnd(ns);
        int s2 = d0 * I.S + st.rnd(ns);
        n = st.rn[r * I.NS + s2];
        if (I.nmax[n][s] < 0) continue;
      } else {
        r = st.rnd(I.R); s = st.rnd(I.NS);
        if (st.rdCnt[r * I.D + s / I.S] == 0) continue;
        n = I.working[s][st.rnd(I.working[s].size())];
      }
      if (n == st.rn[r * I.NS + s]) continue;
      int L = 1 + (st.rnd(2) ? st.rnd(6) : 0);
      oldN.clear();
      for (int k = 0; k < L; k++) {
        int ss = s + k * I.S;
        if (ss >= I.NS || I.nmax[n][ss] < 0) break;
        oldN.push_back({ss, st.rn[r * I.NS + ss]});
        st.setNurse(r, ss, n);
      }
      long long delta = (HW ? st.pen(HW) : st.total()) - before;
      if (delta > 0 && st.urand() >= exp(-delta / T)) {
        for (auto& [ss, on] : oldN) st.setNurse(r, ss, on);
      }
    }
    if (st.hard == 0 && st.total() < best.cost) best = snapshot(st);
  }
  // final nurse descent
  loadSol(st, best);
  for (int pass = 0; pass < 5; pass++) {
    bool imp = false;
    for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) {
      if (st.rdCnt[r * I.D + s / I.S] == 0) continue;
      long long cur = st.total(); int bn = st.rn[r * I.NS + s];
      for (int n : I.working[s]) { st.setNurse(r, s, n); if (st.total() < cur) { cur = st.total(); bn = n; imp = true; } }
      st.setNurse(r, s, bn);
    }
    if (!imp) break;
  }
  if (st.hard == 0 && st.total() < best.cost) best = snapshot(st);
  if (tid == 0) fprintf(stderr, "iters=%lld best=%lld\n", it, best.cost);
  return best;
}

void writeSol(const Sol& so, const string& fn) {
  json out; out["patients"] = json::array();
  for (int p = 0; p < I.P; p++) {
    json jp; jp["id"] = I.pid[p];
    if (so.adm[p] < 0) jp["admission_day"] = "none";
    else { jp["admission_day"] = so.adm[p]; jp["room"] = I.rid[so.room[p]]; jp["operating_theater"] = I.tid[so.ot[p]]; }
    out["patients"].push_back(jp);
  }
  out["nurses"] = json::array();
  for (int n = 0; n < I.N; n++) {
    json jn; jn["id"] = I.nid[n]; jn["assignments"] = json::array();
    for (int s = 0; s < I.NS; s++) {
      if (I.nmax[n][s] < 0) continue;
      json a; a["day"] = s / I.S; a["shift"] = I.shiftNames[s % I.S]; a["rooms"] = json::array();
      for (int r = 0; r < I.R; r++) if (so.rn[r * I.NS + s] == n) a["rooms"].push_back(I.rid[r]);
      jn["assignments"].push_back(a);
    }
    out["nurses"].push_back(jn);
  }
  ofstream f(fn); f << out.dump(1) << "\n";
}

int main(int argc, char** argv) {
  t0 = Clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  readInst(argv[1]);
  timeLimit = atof(argv[3]);
  uint64_t seed = strtoull(argv[4], 0, 10);
  double endTime = max(0.5, timeLimit - max(1.5, timeLimit * 0.01));
  NT = getenv("NT") ? atoi(getenv("NT")) : 4;
  if (getenv("NEPOCH")) NEPOCH = atoi(getenv("NEPOCH"));
  epochBest.assign(NT, Sol());
  barrier<> bar(NT); syncBar = &bar;
  vector<Sol> res(NT);
  vector<thread> th;
  for (int k = 0; k < NT; k++) th.emplace_back([&, k] { res[k] = runSA(seed * 1000003ULL + k * 7919ULL + 1, endTime, k); });
  for (auto& t : th) t.join();
  int bi = 0;
  for (int k = 0; k < NT; k++) { fprintf(stderr, "thread %d cost %lld\n", k, res[k].cost); if (res[k].cost < res[bi].cost) bi = k; }
  writeSol(res[bi], argv[2]);
  fprintf(stderr, "final cost %lld time %.1f\n", res[bi].cost, elapsed());
}
