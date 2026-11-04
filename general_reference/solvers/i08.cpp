#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static const ll WH = 100000; // weight for hard violations

struct Inst {
  int D, SP, NS, P, O, E, R, T, SG, N, A;
  int w_age, w_skill, w_cont, w_wl, w_open, w_tr, w_delay, w_unsch;
  vector<string> pid, rid, tid, nid, sname, oid;
  vector<int> gender, age, los, rel, last, dur, surg, mand, fixroom;
  vector<vector<int>> wl, sk;
  vector<vector<char>> incomp;
  vector<int> cap;
  vector<vector<int>> avail, smax;
  vector<int> nskill;
  vector<vector<int>> maxload; // [n][s], -1 not working
  vector<vector<int>> working; // [s] -> nurses
  vector<vector<int>> nurseShifts;
};
Inst I;

void readInst(const string& fn) {
  ifstream is(fn); json j; is >> j;
  I.D = j["days"]; I.SP = j["shift_types"].size(); I.NS = I.D * I.SP;
  for (auto& s : j["shift_types"]) I.sname.push_back(s);
  map<string,int> agemap; int k=0; for (auto& a : j["age_groups"]) agemap[a] = k++; I.A = k;
  auto& w = j["weights"];
  I.w_age = w["room_mixed_age"]; I.w_skill = w["room_nurse_skill"]; I.w_cont = w["continuity_of_care"];
  I.w_wl = w["nurse_eccessive_workload"]; I.w_open = w["open_operating_theater"]; I.w_tr = w["surgeon_transfer"];
  I.w_delay = w["patient_delay"]; I.w_unsch = w["unscheduled_optional"];
  map<string,int> rmap, tmap, smap;
  I.R = j["rooms"].size();
  for (int r=0;r<I.R;r++){ I.rid.push_back(j["rooms"][r]["id"]); rmap[I.rid[r]]=r; I.cap.push_back(j["rooms"][r]["capacity"]); }
  I.T = j["operating_theaters"].size();
  for (int t=0;t<I.T;t++){ I.tid.push_back(j["operating_theaters"][t]["id"]); tmap[I.tid[t]]=t; I.avail.push_back(j["operating_theaters"][t]["availability"].get<vector<int>>()); }
  I.SG = j["surgeons"].size();
  for (int s=0;s<I.SG;s++){ smap[j["surgeons"][s]["id"]]=s; I.smax.push_back(j["surgeons"][s]["max_surgery_time"].get<vector<int>>()); }
  I.P = j["patients"].size(); I.O = j["occupants"].size(); I.E = I.P + I.O;
  auto addCommon = [&](json& x) {
    I.gender.push_back(x["gender"] == "A" ? 0 : 1);
    I.age.push_back(agemap[x["age_group"]]);
    I.los.push_back(x["length_of_stay"]);
    I.wl.push_back(x["workload_produced"].get<vector<int>>());
    I.sk.push_back(x["skill_level_required"].get<vector<int>>());
  };
  for (int p=0;p<I.P;p++){
    json x = j["patients"][p];
    I.pid.push_back(x["id"]); addCommon(x);
    I.mand.push_back(x["mandatory"].get<bool>());
    I.rel.push_back(x["surgery_release_day"]);
    I.last.push_back(I.mand[p] ? (int)x["surgery_due_day"] : I.D-1);
    I.dur.push_back(x["surgery_duration"]);
    I.surg.push_back(smap[x["surgeon_id"]]);
    vector<char> inc(I.R,0); for (auto& r : x["incompatible_room_ids"]) inc[rmap[r]]=1;
    I.incomp.push_back(inc); I.fixroom.push_back(-1);
  }
  for (int o=0;o<I.O;o++){
    json x = j["occupants"][o];
    I.pid.push_back(x["id"]); addCommon(x);
    I.mand.push_back(1); I.rel.push_back(0); I.last.push_back(0); I.dur.push_back(0); I.surg.push_back(-1);
    I.incomp.push_back(vector<char>(I.R,0)); I.fixroom.push_back(rmap[x["room_id"]]);
  }
  I.N = j["nurses"].size();
  I.working.assign(I.NS, {});
  for (int n=0;n<I.N;n++){
    auto& x = j["nurses"][n]; I.nid.push_back(x["id"]); I.nskill.push_back(x["skill_level"]);
    vector<int> ml(I.NS,-1); vector<int> lst;
    for (auto& ws : x["working_shifts"]) {
      int d = ws["day"]; string sh = ws["shift"]; int si=0; while (I.sname[si]!=sh) si++;
      int s = d*I.SP+si; ml[s] = ws["max_load"]; I.working[s].push_back(n); lst.push_back(s);
    }
    I.maxload.push_back(ml); I.nurseShifts.push_back(lst);
  }
}

struct RNG { uint64_t s; RNG(uint64_t x){s=x*0x9E3779B97F4A7C15ULL+12345;} uint64_t next(){ s^=s<<13; s^=s>>7; s^=s<<17; return s;} int operator()(int n){ return (int)(next()%n);} double dbl(){ return (next()>>11)*(1.0/9007199254740992.0);} };

struct Sol { vector<int> adm, room, ot; vector<int> rsn; ll cost=LLONG_MAX; };

struct State {
  vector<int> adm, room, ot;
  vector<int> rdcnt, rdg, rdage; // [r*D+d], [..*2+g], [..*A+a]
  vector<vector<int>> rdlist;
  vector<int> rsn; // [r*NS+s]
  vector<int> nload; // [n*NS+s]
  vector<int> pnc; // [e*N+n]
  vector<int> otload; // [t*D+d]
  vector<int> sload; // [sg*D+d]
  vector<int> sdt; // [(sg*D+d)*T+t]
  ll soft=0, hard=0;
  ll total() const { return soft + WH*hard; }

  void rdCost(int r, int d, int sign) {
    int i = r*I.D+d; int c = rdcnt[i];
    ll h = max(0, c - I.cap[r]) + min(rdg[2*i], rdg[2*i+1]);
    ll s = 0;
    if (c > 0) { int mn=-1,mx=-1; for (int a=0;a<I.A;a++) if (rdage[i*I.A+a]) { if(mn<0) mn=a; mx=a; } s = (ll)I.w_age*(mx-mn); }
    hard += sign*h; soft += sign*s;
  }
  void nCost(int n, int s, int sign) {
    int ex = nload[n*I.NS+s] - I.maxload[n][s]; if (ex>0) soft += sign*(ll)I.w_wl*ex;
  }
  void otCost(int t, int d, int sign) {
    int l = otload[t*I.D+d]; if (l>0) soft += sign*I.w_open; if (l > I.avail[t][d]) hard += sign*(l-I.avail[t][d]);
  }
  void sCost(int g, int d, int sign) {
    int i=g*I.D+d; int l = sload[i]; if (l > I.smax[g][d]) hard += sign*(l-I.smax[g][d]);
    int c=0; for (int t=0;t<I.T;t++) if (sdt[i*I.T+t]) c++; if (c>1) soft += sign*(ll)I.w_tr*(c-1);
  }
  ll unschCost(int e) { return I.mand[e] ? WH : I.w_unsch; }

  void init(RNG& rng) {
    adm.assign(I.E,-1); room.assign(I.E,-1); ot.assign(I.E,-1);
    rdcnt.assign(I.R*I.D,0); rdg.assign(I.R*I.D*2,0); rdage.assign(I.R*I.D*I.A,0); rdlist.assign(I.R*I.D,{});
    rsn.assign(I.R*I.NS,0); nload.assign(I.N*I.NS,0); pnc.assign(I.E*I.N,0);
    otload.assign(I.T*I.D,0); sload.assign(I.SG*I.D,0); sdt.assign(I.SG*I.D*I.T,0);
    soft=0; hard=0;
    for (int r=0;r<I.R;r++) for (int s=0;s<I.NS;s++) rsn[r*I.NS+s] = I.working[s][rng(I.working[s].size())];
    for (int p=0;p<I.P;p++) { if (I.mand[p]) hard += 1; else soft += I.w_unsch; }
    for (int o=I.P;o<I.E;o++) add(o, 0, I.fixroom[o], -1, true);
  }

  void add(int e, int d, int r, int t, bool occ=false) {
    adm[e]=d; room[e]=r; ot[e]=t;
    int end = min(I.D, d+I.los[e]);
    int sk_off = occ ? 0 : d*I.SP;
    for (int dd=d; dd<end; dd++) {
      int i=r*I.D+dd;
      rdCost(r,dd,-1); rdcnt[i]++; rdg[2*i+I.gender[e]]++; rdage[i*I.A+I.age[e]]++; rdCost(r,dd,1);
      rdlist[i].push_back(e);
      for (int k=0;k<I.SP;k++) {
        int s = dd*I.SP+k, ii = s - sk_off; int n = rsn[r*I.NS+s];
        int df = I.sk[e][ii] - I.nskill[n]; if (df>0) soft += (ll)I.w_skill*df;
        nCost(n,s,-1); nload[n*I.NS+s] += I.wl[e][ii]; nCost(n,s,1);
        if (pnc[e*I.N+n]++ == 0) soft += I.w_cont;
      }
    }
    if (occ) return;
    if (I.mand[e]) hard -= 1; else soft -= I.w_unsch;
    if (I.incomp[e][r]) hard += 1;
    soft += (ll)I.w_delay*(d - I.rel[e]);
    if (d < I.rel[e] || d > I.last[e]) hard += 1;
    otCost(t,d,-1); otload[t*I.D+d] += I.dur[e]; otCost(t,d,1);
    int g = I.surg[e];
    sCost(g,d,-1); sload[g*I.D+d] += I.dur[e]; sdt[(g*I.D+d)*I.T+t]++; sCost(g,d,1);
  }
  void remove(int e) {
    int d=adm[e], r=room[e], t=ot[e];
    int end = min(I.D, d+I.los[e]);
    int sk_off = d*I.SP;
    for (int dd=d; dd<end; dd++) {
      int i=r*I.D+dd;
      rdCost(r,dd,-1); rdcnt[i]--; rdg[2*i+I.gender[e]]--; rdage[i*I.A+I.age[e]]--; rdCost(r,dd,1);
      auto& L = rdlist[i]; for (size_t q=0;q<L.size();q++) if (L[q]==e) { L[q]=L.back(); L.pop_back(); break; }
      for (int k=0;k<I.SP;k++) {
        int s = dd*I.SP+k, ii = s - sk_off; int n = rsn[r*I.NS+s];
        int df = I.sk[e][ii] - I.nskill[n]; if (df>0) soft -= (ll)I.w_skill*df;
        nCost(n,s,-1); nload[n*I.NS+s] -= I.wl[e][ii]; nCost(n,s,1);
        if (--pnc[e*I.N+n] == 0) soft -= I.w_cont;
      }
    }
    if (I.mand[e]) hard += 1; else soft += I.w_unsch;
    if (I.incomp[e][r]) hard -= 1;
    soft -= (ll)I.w_delay*(d - I.rel[e]);
    if (d < I.rel[e] || d > I.last[e]) hard -= 1;
    otCost(t,d,-1); otload[t*I.D+d] -= I.dur[e]; otCost(t,d,1);
    int g = I.surg[e];
    sCost(g,d,-1); sload[g*I.D+d] -= I.dur[e]; sdt[(g*I.D+d)*I.T+t]--; sCost(g,d,1);
    adm[e]=-1; room[e]=-1; ot[e]=-1;
  }
  void setNurse(int r, int s, int n2) {
    int n1 = rsn[r*I.NS+s]; if (n1==n2) return;
    int d = s / I.SP;
    nCost(n1,s,-1); nCost(n2,s,-1);
    for (int e : rdlist[r*I.D+d]) {
      int ii = (e>=I.P) ? s : s - adm[e]*I.SP;
      int req = I.sk[e][ii];
      int a = req - I.nskill[n1]; if (a>0) soft -= (ll)I.w_skill*a;
      int b = req - I.nskill[n2]; if (b>0) soft += (ll)I.w_skill*b;
      nload[n1*I.NS+s] -= I.wl[e][ii]; nload[n2*I.NS+s] += I.wl[e][ii];
      if (--pnc[e*I.N+n1]==0) soft -= I.w_cont;
      if (pnc[e*I.N+n2]++==0) soft += I.w_cont;
    }
    nCost(n1,s,1); nCost(n2,s,1);
    rsn[r*I.NS+s] = n2;
  }
  void init2(const Sol& b) {
    adm.assign(I.E,-1); room.assign(I.E,-1); ot.assign(I.E,-1);
    rdcnt.assign(I.R*I.D,0); rdg.assign(I.R*I.D*2,0); rdage.assign(I.R*I.D*I.A,0); rdlist.assign(I.R*I.D,{});
    nload.assign(I.N*I.NS,0); pnc.assign(I.E*I.N,0);
    otload.assign(I.T*I.D,0); sload.assign(I.SG*I.D,0); sdt.assign(I.SG*I.D*I.T,0);
    soft=0; hard=0; rsn = b.rsn;
    for (int p=0;p<I.P;p++) { if (I.mand[p]) hard += 1; else soft += I.w_unsch; }
    for (int o=I.P;o<I.E;o++) add(o, 0, I.fixroom[o], -1, true);
    for (int p=0;p<I.P;p++) if (b.adm[p]>=0) add(p, b.adm[p], b.room[p], b.ot[p]);
  }
  void save(Sol& b) { b.adm=adm; b.room=room; b.ot=ot; b.rsn=rsn; b.cost=total(); }
};

void greedyInsert(State& st, int p, RNG& rng) {
  ll best = LLONG_MAX; int bd=-1, br=-1, bt=-1;
  int hi = min(I.last[p], I.D-1);
  for (int d=I.rel[p]; d<=hi; d++) for (int r=0;r<I.R;r++) {
    if (I.incomp[p][r]) continue;
    for (int t=0;t<I.T;t++) {
      st.add(p,d,r,t); ll c = st.total(); st.remove(p);
      if (c < best || (c==best && rng(3)==0)) { best=c; bd=d; br=r; bt=t; }
    }
  }
  if (bd>=0 && (I.mand[p] || best < st.total())) st.add(p,bd,br,bt);
}

atomic<bool> stopFlag(false);
mutex gmu; Sol gbest; int NSYNC = 10;
int BESTOT = 1;

void runSA(int tid, uint64_t seed, double tlimit, chrono::steady_clock::time_point t0, Sol& out) {
  RNG rng(seed);
  State st; st.init(rng);
  // greedy: nurse assign occupant rooms initially random; insert patients
  vector<int> order(I.P); iota(order.begin(), order.end(), 0);
  shuffle(order.begin(), order.end(), std::mt19937(seed));
  stable_sort(order.begin(), order.end(), [&](int a, int b){ if (I.mand[a]!=I.mand[b]) return I.mand[a]>I.mand[b]; return I.last[a]-I.rel[a] < I.last[b]-I.rel[b]; });
  for (int p : order) greedyInsert(st, p, rng);
  Sol best; if (st.hard==0) st.save(best);
  auto elapsed = [&](){ return chrono::duration<double>(chrono::steady_clock::now()-t0).count(); };
  double start = elapsed();
  double T0 = getenv("T0")?atof(getenv("T0")):40.0, Tend = getenv("TE")?atof(getenv("TE")):0.3;
  double temp = T0;
  long long it = 0; int syncIdx = 1;
  double dur = tlimit - start; if (dur < 0.1) dur = 0.1;
  while (true) {
    if ((it & 1023) == 0) {
      double el = elapsed(); if (el >= tlimit) break;
      double frac = (el - start)/dur; temp = T0 * pow(Tend/T0, frac);
      if (NSYNC > 0 && frac >= (double)syncIdx / NSYNC) {
        syncIdx++;
        lock_guard<mutex> lk(gmu);
        if (best.cost < gbest.cost) gbest = best;
        else if (gbest.cost < best.cost) { st.init2(gbest); best = gbest; }
      }
    }
    it++;
    ll old = st.total();
    int mv = rng(100);
    if (mv < 42) {
      int p = rng(I.P);
      if (st.adm[p] < 0) {
        int hi = min(I.last[p], I.D-1); if (hi < I.rel[p]) continue;
        int d = I.rel[p] + rng(hi - I.rel[p] + 1), r = rng(I.R), t = rng(I.T);
        if (I.incomp[p][r]) continue;
        if (BESTOT) { ll bc=LLONG_MAX; int bt=t; for (int tt=0;tt<I.T;tt++){ st.add(p,d,r,tt); ll c=st.total(); st.remove(p); if (c<bc){bc=c;bt=tt;} } t=bt; }
        st.add(p,d,r,t);
        ll delta = st.total() - old;
        if (delta > 0 && rng.dbl() >= exp(-delta/temp)) st.remove(p);
      } else {
        int od=st.adm[p], orr=st.room[p], ot=st.ot[p];
        int k = rng(100);
        if (k < 6 && !I.mand[p]) {
          st.remove(p);
          ll delta = st.total() - old;
          if (delta > 0 && rng.dbl() >= exp(-delta/temp)) st.add(p,od,orr,ot);
          continue;
        }
        int d=od, r=orr, t=ot;
        int hi = min(I.last[p], I.D-1);
        if (k < 35) r = rng(I.R);
        else if (k < 60) { d = I.rel[p] + rng(hi - I.rel[p] + 1); }
        else if (k < 75) { int dd = od + (rng(2)?1:-1); if (dd<I.rel[p]||dd>hi) continue; d=dd; }
        else if (k < 88) t = rng(I.T);
        else { d = I.rel[p] + rng(hi - I.rel[p] + 1); r = rng(I.R); t = rng(I.T); }
        if (I.incomp[p][r]) continue;
        if (d==od && r==orr && t==ot) continue;
        st.remove(p);
        if (k < 75 && BESTOT) { ll bc=LLONG_MAX; int bt=t; for (int tt=0;tt<I.T;tt++){ st.add(p,d,r,tt); ll c=st.total(); st.remove(p); if (c<bc){bc=c;bt=tt;} } t=bt; }
        st.add(p,d,r,t);
        ll delta = st.total() - old;
        if (delta > 0 && rng.dbl() >= exp(-delta/temp)) { st.remove(p); st.add(p,od,orr,ot); }
      }
    } else if (mv < 50) {
      // full slot swap between two patients, or replace scheduled optional with unscheduled
      int p = rng(I.P), q = rng(I.P);
      if (p==q || st.adm[p]<0) continue;
      int dp=st.adm[p], rp=st.room[p], tp=st.ot[p];
      if (st.adm[q] >= 0) {
        int dq=st.adm[q], rq=st.room[q], tq=st.ot[q];
        if (dq==dp && rq==rp) continue;
        if (dq < I.rel[p] || dq > I.last[p] || dp < I.rel[q] || dp > I.last[q]) continue;
        if (I.incomp[p][rq] || I.incomp[q][rp]) continue;
        st.remove(p); st.remove(q); st.add(p,dq,rq,tq); st.add(q,dp,rp,tp);
        ll delta = st.total() - old;
        if (delta > 0 && rng.dbl() >= exp(-delta/temp)) { st.remove(p); st.remove(q); st.add(p,dp,rp,tp); st.add(q,dq,rq,tq); }
      } else {
        if (I.mand[p]) continue;
        if (dp < I.rel[q] || dp > I.last[q] || I.incomp[q][rp]) continue;
        st.remove(p); st.add(q,dp,rp,tp);
        ll delta = st.total() - old;
        if (delta > 0 && rng.dbl() >= exp(-delta/temp)) { st.remove(q); st.add(p,dp,rp,tp); }
      }
    } else if (mv < 55) {
      // swap rooms of two scheduled patients
      int p = rng(I.P), q = rng(I.P);
      if (p==q || st.adm[p]<0 || st.adm[q]<0 || st.room[p]==st.room[q]) continue;
      if (I.incomp[p][st.room[q]] || I.incomp[q][st.room[p]]) continue;
      int dp=st.adm[p], rp=st.room[p], tp=st.ot[p], dq=st.adm[q], rq=st.room[q], tq=st.ot[q];
      st.remove(p); st.remove(q); st.add(p,dp,rq,tp); st.add(q,dq,rp,tq);
      ll delta = st.total() - old;
      if (delta > 0 && rng.dbl() >= exp(-delta/temp)) { st.remove(p); st.remove(q); st.add(p,dp,rp,tp); st.add(q,dq,rq,tq); }
    } else if (mv < 72) {
      // directed: give a room-shift in p's stay to a nurse already caring for p
      int e = rng(I.E); if (st.adm[e] < 0) continue;
      int d0 = st.adm[e], end = min(I.D, d0 + I.los[e]); int r = st.room[e];
      int s = (d0 + rng(end-d0))*I.SP + rng(I.SP);
      static thread_local vector<int> cand; cand.clear();
      for (int n : I.working[s]) if (st.pnc[e*I.N+n] > 0) cand.push_back(n);
      if (cand.empty()) continue;
      int n2 = cand[rng(cand.size())]; int n1 = st.rsn[r*I.NS+s]; if (n1==n2) continue;
      st.setNurse(r,s,n2);
      ll delta = st.total() - old;
      if (delta > 0 && rng.dbl() >= exp(-delta/temp)) st.setNurse(r,s,n1);
    } else if (mv < 85) {
      int r = rng(I.R), s = rng(I.NS);
      if (st.rdlist[r*I.D + s/I.SP].empty()) continue;
      auto& W = I.working[s]; int n2 = W[rng(W.size())]; int n1 = st.rsn[r*I.NS+s];
      if (n1==n2) continue;
      st.setNurse(r,s,n2);
      ll delta = st.total() - old;
      if (delta > 0 && rng.dbl() >= exp(-delta/temp)) st.setNurse(r,s,n1);
    } else if (mv < 92) {
      // nurse block: assign nurse n to room r for consecutive shifts of same type
      int r = rng(I.R), s = rng(I.NS);
      if (st.rdlist[r*I.D + s/I.SP].empty()) continue;
      auto& W = I.working[s]; int n2 = W[rng(W.size())];
      vector<pair<int,int>> ch;
      for (int ss = s; ss < I.NS && (int)ch.size() < 8; ss += I.SP) {
        if (I.maxload[n2][ss] < 0) break;
        int n1 = st.rsn[r*I.NS+ss]; if (n1!=n2) { ch.push_back({ss,n1}); st.setNurse(r,ss,n2); }
      }
      for (int ss = s - I.SP; ss >= 0 && (int)ch.size() < 12; ss -= I.SP) {
        if (I.maxload[n2][ss] < 0) break;
        int n1 = st.rsn[r*I.NS+ss]; if (n1!=n2) { ch.push_back({ss,n1}); st.setNurse(r,ss,n2); }
      }
      if (ch.empty()) continue;
      ll delta = st.total() - old;
      if (delta > 0 && rng.dbl() >= exp(-delta/temp)) { for (int q=ch.size()-1;q>=0;q--) st.setNurse(r,ch[q].first,ch[q].second); }
    } else if (mv < 95) {
      // exchange full room sets of two nurses in a shift
      int s = rng(I.NS); auto& W = I.working[s]; if (W.size()<2) continue;
      int n1 = W[rng(W.size())], n2 = W[rng(W.size())]; if (n1==n2) continue;
      int cnt=0; static thread_local vector<int> rs1, rs2; rs1.clear(); rs2.clear();
      for (int r=0;r<I.R;r++){ int n=st.rsn[r*I.NS+s]; if(n==n1) rs1.push_back(r); else if(n==n2) rs2.push_back(r); }
      cnt = rs1.size()+rs2.size(); if (!cnt) continue;
      for (int r: rs1) st.setNurse(r,s,n2); for (int r: rs2) st.setNurse(r,s,n1);
      ll delta = st.total() - old;
      if (delta > 0 && rng.dbl() >= exp(-delta/temp)) { for (int r: rs1) st.setNurse(r,s,n1); for (int r: rs2) st.setNurse(r,s,n2); }
    } else {
      // swap nurses of two rooms in same shift
      int s = rng(I.NS), r1 = rng(I.R), r2 = rng(I.R);
      if (r1==r2) continue;
      int n1 = st.rsn[r1*I.NS+s], n2 = st.rsn[r2*I.NS+s]; if (n1==n2) continue;
      if (st.rdlist[r1*I.D + s/I.SP].empty() && st.rdlist[r2*I.D + s/I.SP].empty()) continue;
      st.setNurse(r1,s,n2); st.setNurse(r2,s,n1);
      ll delta = st.total() - old;
      if (delta > 0 && rng.dbl() >= exp(-delta/temp)) { st.setNurse(r1,s,n1); st.setNurse(r2,s,n2); }
    }
    if (st.hard==0 && st.total() < best.cost) st.save(best);
  }
  fprintf(stderr, "thread %d: iters %lld best %lld final %lld (hard %lld)\n", tid, it, best.cost, st.total(), st.hard);
  if (best.cost == LLONG_MAX) { st.save(best); best.cost = LLONG_MAX-1; }
  out = best;
}

void writeSol(const Sol& b, const string& fn) {
  json j; j["patients"] = json::array();
  for (int p=0;p<I.P;p++) {
    json x; x["id"] = I.pid[p];
    if (b.adm[p] < 0) x["admission_day"] = "none";
    else { x["admission_day"] = b.adm[p]; x["room"] = I.rid[b.room[p]]; x["operating_theater"] = I.tid[b.ot[p]]; }
    j["patients"].push_back(x);
  }
  // occupancy
  vector<vector<char>> occ(I.R, vector<char>(I.D,0));
  for (int e=0;e<I.E;e++) {
    int d = e<I.P ? b.adm[e] : 0; int r = e<I.P ? b.room[e] : I.fixroom[e];
    if (d<0) continue; for (int dd=d; dd<min(I.D,d+I.los[e]); dd++) occ[r][dd]=1;
  }
  j["nurses"] = json::array();
  for (int n=0;n<I.N;n++) {
    json x; x["id"] = I.nid[n]; x["assignments"] = json::array();
    for (int s : I.nurseShifts[n]) {
      json a; a["day"] = s/I.SP; a["shift"] = I.sname[s%I.SP]; a["rooms"] = json::array();
      for (int r=0;r<I.R;r++) if (occ[r][s/I.SP] && b.rsn[r*I.NS+s]==n) a["rooms"].push_back(I.rid[r]);
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  ofstream os(fn); os << j.dump(1) << endl;
}

int main(int argc, char** argv) {
  auto t0 = chrono::steady_clock::now();
  if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
  string inF = argv[1], outF = argv[2]; double tl = atof(argv[3]); uint64_t seed = atoll(argv[4]);
  readInst(inF);
  if (getenv("NSYNC")) NSYNC = atoi(getenv("NSYNC"));
  if (getenv("BESTOT")) BESTOT = atoi(getenv("BESTOT"));
  double limit = tl - max(1.0, tl*0.015);
  int NT = 4;
  vector<Sol> res(NT); vector<thread> th;
  for (int i=0;i<NT;i++) th.emplace_back(runSA, i, seed*1000+i*7919+1, limit, t0, ref(res[i]));
  for (auto& t : th) t.join();
  int bi = -1; for (int i=0;i<NT;i++) if (res[i].cost < LLONG_MAX && (bi<0 || res[i].cost < res[bi].cost)) bi = i;
  if (bi < 0) bi = 0;
  if (res[bi].cost >= LLONG_MAX-1) fprintf(stderr, "WARNING: no feasible solution found\n");
  fprintf(stderr, "best cost %lld\n", res[bi].cost);
  writeSol(res[bi], outF);
  return 0;
}
