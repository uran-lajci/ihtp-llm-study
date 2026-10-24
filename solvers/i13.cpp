#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

// ---------------- Instance ----------------
struct Person { int gender, age, los; vector<int> wl, sk; string id; int room=-1; };
struct Instance {
  int D, S=3, NS, L, A, P, O, R, T, U, N;
  ll w[8];
  vector<string> shiftNames, ageNames;
  vector<Person> per; // patients then occupants
  vector<int> mand, rel, last, surg, dur;
  vector<vector<int>> compRooms; // per patient
  vector<string> roomId, otId, nurseId;
  vector<int> cap;
  vector<vector<int>> otAvail, surgMax; // [t][d], [u][d]
  vector<int> nskill;
  vector<vector<int>> nmax; // [n][s] -1 if not working
  vector<vector<int>> nursesIn; // [s]
  void load(const string& f) {
    ifstream in(f); json j; in >> j;
    D = j["days"]; L = j["skill_levels"]; NS = D*S;
    for (auto& s : j["shift_types"]) shiftNames.push_back(s);
    S = shiftNames.size(); NS = D*S;
    for (auto& s : j["age_groups"]) ageNames.push_back(s);
    A = ageNames.size();
    const char* wn[8] = {"room_mixed_age","room_nurse_skill","continuity_of_care","nurse_eccessive_workload","open_operating_theater","surgeon_transfer","patient_delay","unscheduled_optional"};
    for (int i=0;i<8;i++) w[i] = j["weights"][wn[i]];
    map<string,int> rmap, smap, tmap, amap, shmap;
    for (int i=0;i<A;i++) amap[ageNames[i]]=i;
    for (int i=0;i<S;i++) shmap[shiftNames[i]]=i;
    R = j["rooms"].size();
    for (int r=0;r<R;r++){ roomId.push_back(j["rooms"][r]["id"]); cap.push_back(j["rooms"][r]["capacity"]); rmap[roomId[r]]=r; }
    T = j["operating_theaters"].size();
    for (int t=0;t<T;t++){ otId.push_back(j["operating_theaters"][t]["id"]); otAvail.push_back(j["operating_theaters"][t]["availability"].get<vector<int>>()); }
    U = j["surgeons"].size();
    for (int u=0;u<U;u++){ smap[j["surgeons"][u]["id"]] = u; surgMax.push_back(j["surgeons"][u]["max_surgery_time"].get<vector<int>>()); }
    P = j["patients"].size(); O = j["occupants"].size();
    for (auto& jp : j["patients"]) {
      Person q; q.id = jp["id"]; q.gender = jp["gender"]=="A"?0:1; q.age = amap[jp["age_group"]]; q.los = jp["length_of_stay"];
      q.wl = jp["workload_produced"].get<vector<int>>(); q.sk = jp["skill_level_required"].get<vector<int>>();
      per.push_back(q);
      bool m = jp["mandatory"]; mand.push_back(m); rel.push_back(jp["surgery_release_day"]);
      last.push_back(m ? (int)jp["surgery_due_day"] : D-1);
      surg.push_back(smap[jp["surgeon_id"]]); dur.push_back(jp["surgery_duration"]);
      set<int> inc; for (auto& x : jp["incompatible_room_ids"]) inc.insert(rmap[x]);
      vector<int> cr; for (int r=0;r<R;r++) if (!inc.count(r)) cr.push_back(r);
      compRooms.push_back(cr);
    }
    for (auto& jp : j["occupants"]) {
      Person q; q.id = jp["id"]; q.gender = jp["gender"]=="A"?0:1; q.age = amap[jp["age_group"]]; q.los = jp["length_of_stay"];
      q.wl = jp["workload_produced"].get<vector<int>>(); q.sk = jp["skill_level_required"].get<vector<int>>();
      q.room = rmap[jp["room_id"]]; per.push_back(q);
    }
    N = j["nurses"].size(); nmax.assign(N, vector<int>(NS,-1)); nursesIn.assign(NS,{});
    for (int n=0;n<N;n++){ auto& jn=j["nurses"][n]; nurseId.push_back(jn["id"]); nskill.push_back(jn["skill_level"]);
      for (auto& ws : jn["working_shifts"]) { int s = (int)ws["day"]*S + shmap[ws["shift"]]; nmax[n][s] = ws["max_load"]; nursesIn[s].push_back(n);} }
  }
};
Instance I;
ll HW = 300;   // per gender/capacity violation
ll HM = 5;     // per minute overtime
int NURSEP=100; int BLK=10, BLW=4; int RRPM=2, RRK=4; double PWMIN=0.5; int SHIFTP=50; double FEAST=2000; double PWMAX=10000; double TS=100, TE=0.5;
static double envd(const char* n,double d){ const char* v=getenv(n); return v?atof(v):d; }

// ---------------- State ----------------
struct State {
  mt19937_64 rng;
  vector<int> adm, room, ot;
  vector<int> rdCnt, rdG, rdAge; // r*D+d ; *2 ; *A
  vector<vector<int>> rdList;
  vector<int> rsWl, rsSk; // r*NS+s ; *L
  vector<int> nurse; // r*NS+s
  vector<int> nLoad; // n*NS+s
  vector<int> pn; // i*N+n
  vector<int> pdist;
  vector<int> otLoad, surgLoad, surgOt; // t*D+d, u*D+d, (u*D+d)*T+t
  vector<int> surgCnt; // u*D+d -> number of distinct ots
  ll cost=0, hard=0, hR=0, hM=0; ll hw=HW, hm=HM;
  void setPen(ll nw, ll nm){ ll soft=cost-hw*hR-hm*hM; hw=nw; hm=nm; cost=soft+hw*hR+hm*hM; }
  int rnd(int n){ return (int)(rng()%n); }
  double rnd01(){ return (rng()>>11)*(1.0/9007199254740992.0); }

  ll ageC(int k) const { int mn=-1,mx=-1; for(int a=0;a<I.A;a++) if(rdAge[k*I.A+a]){ if(mn<0)mn=a; mx=a;} return mn<0?0:(mx-mn)*I.w[0]; }
  ll dayHard(int k, int r) const { int c = min(rdG[2*k],rdG[2*k+1]) + max(0, rdCnt[k]-I.cap[r]); return c; }
  ll skillC(int k, int n) const { if(n<0) return 0; int sk=I.nskill[n]; ll c=0; for(int l=sk+1;l<I.L;l++) c+= (ll)rsSk[k*I.L+l]*(l-sk); return c*I.w[1]; }
  ll excC(int n,int s) const { int x = nLoad[n*I.NS+s]-I.nmax[n][s]; return x>0? x*I.w[3]:0; }

  // add (sign=+1) or remove (sign=-1) person i in room r from day d
  ll placeRoom(int i, int r, int d, int sign) {
    const Person& q = I.per[i]; ll delta=0;
    int e = min(I.D, d+q.los);
    for (int dd=d; dd<e; dd++) {
      int k = r*I.D+dd;
      ll b = ageC(k); ll hb = dayHard(k,r);
      rdCnt[k]+=sign; rdG[2*k+q.gender]+=sign; rdAge[k*I.A+q.age]+=sign;
      if (sign>0) rdList[k].push_back(i); else { auto& v=rdList[k]; for(size_t x=0;x<v.size();x++) if(v[x]==i){v[x]=v.back();v.pop_back();break;} }
      ll ha = dayHard(k,r);
      delta += ageC(k)-b + (ha-hb)*hw; hard += ha-hb; hR += ha-hb;
      for (int sh=0; sh<I.S; sh++) {
        int s = dd*I.S+sh; int rs = r*I.NS+s; int relS = s - d*I.S;
        int wl = q.wl[relS], sk = q.sk[relS];
        int n = nurse[rs];
        rsWl[rs] += sign*wl; rsSk[rs*I.L+sk] += sign;
        if (n>=0) {
          ll eb = excC(n,s); nLoad[n*I.NS+s]+=sign*wl; delta += excC(n,s)-eb;
          if (sk > I.nskill[n]) delta += sign*(sk-I.nskill[n])*I.w[1];
          int& c = pn[i*I.N+n];
          if (sign>0) { if(c==0){pdist[i]++; delta+=I.w[2];} c++; }
          else { c--; if(c==0){pdist[i]--; delta-=I.w[2];} }
        }
      }
    }
    return delta;
  }
  ll placeOT(int p, int t, int d, int sign) {
    ll delta=0; int du=I.dur[p]; int u=I.surg[p];
    int k=t*I.D+d; int b=otLoad[k];
    int ob = max(0,b-I.otAvail[t][d]); otLoad[k]+=sign*du; int oa=max(0,otLoad[k]-I.otAvail[t][d]);
    delta += (oa-ob)*hm; hard += oa-ob; hM += oa-ob;
    delta += ((otLoad[k]>0)-(b>0))*I.w[4];
    int ku=u*I.D+d; int sb=surgLoad[ku]; int sob=max(0,sb-I.surgMax[u][d]); surgLoad[ku]+=sign*du; int soa=max(0,surgLoad[ku]-I.surgMax[u][d]);
    delta += (soa-sob)*hm; hard += soa-sob; hM += soa-sob;
    int& c = surgOt[ku*I.T+t];
    int cb = surgCnt[ku];
    if (sign>0){ if(c==0) surgCnt[ku]++; c++; } else { c--; if(c==0) surgCnt[ku]--; }
    delta += (max(0,surgCnt[ku]-1)-max(0,cb-1))*I.w[5];
    return delta;
  }
  ll place(int p, int d, int r, int t, int sign) {
    if (d<0) return sign*I.w[7];
    ll delta = placeRoom(p,r,d,sign) + placeOT(p,t,d,sign) + sign*(d-I.rel[p])*I.w[6];
    return delta;
  }
  ll movePatient(int p, int d, int r, int t) {
    ll delta = place(p,adm[p],room[p],ot[p],-1);
    adm[p]=d; room[p]=r; ot[p]=t;
    delta += place(p,d,r,t,+1);
    cost += delta; return delta;
  }
  ll setNurse(int r, int s, int n2) {
    int rs=r*I.NS+s; int n1=nurse[rs]; if(n1==n2) return 0;
    ll delta=0; int wl=rsWl[rs];
    delta -= skillC(rs,n1); delta += skillC(rs,n2);
    if (n1>=0){ ll b=excC(n1,s); nLoad[n1*I.NS+s]-=wl; delta+=excC(n1,s)-b; }
    if (n2>=0){ ll b=excC(n2,s); nLoad[n2*I.NS+s]+=wl; delta+=excC(n2,s)-b; }
    int d=s/I.S;
    for (int i : rdList[r*I.D+d]) {
      if (n1>=0){ int& c=pn[i*I.N+n1]; c--; if(c==0){pdist[i]--; delta-=I.w[2];} }
      if (n2>=0){ int& c=pn[i*I.N+n2]; if(c==0){pdist[i]++; delta+=I.w[2];} c++; }
    }
    nurse[rs]=n2; cost+=delta; return delta;
  }
  // p must be unscheduled. returns best (d,r,t) and delta of inserting (relative to unscheduled)
  ll bestInsert(int p, int& bd, int& br, int& bt, double noise) {
    ll best = LLONG_MAX; bd=-1; br=-1; bt=-1;
    for (int d=I.rel[p]; d<=I.last[p]; d++) {
      ll bo=LLONG_MAX; int to=-1;
      for (int t=0;t<I.T;t++) { if (I.otAvail[t][d]==0) continue; ll x=placeOT(p,t,d,+1); placeOT(p,t,d,-1); if (noise>0) x += (ll)(rnd01()*noise); if (x<bo){bo=x;to=t;} }
      if (to<0) continue;
      ll brm=LLONG_MAX; int ro=-1;
      for (int r : I.compRooms[p]) { ll x=placeRoom(p,r,d,+1); placeRoom(p,r,d,-1); if (noise>0) x += (ll)(rnd01()*noise); if (x<brm){brm=x;ro=r;} }
      ll tot = bo + brm + (d-I.rel[p])*I.w[6] - I.w[7];
      if (tot<best){best=tot;bd=d;br=ro;bt=to;}
    }
    return best;
  }
  void init(uint64_t seed) {
    rng.seed(seed);
    int P=I.P, Tot=I.P+I.O;
    adm.assign(P,-1); room.assign(P,-1); ot.assign(P,-1);
    rdCnt.assign(I.R*I.D,0); rdG.assign(I.R*I.D*2,0); rdAge.assign(I.R*I.D*I.A,0); rdList.assign(I.R*I.D,{});
    rsWl.assign(I.R*I.NS,0); rsSk.assign(I.R*I.NS*I.L,0); nurse.assign(I.R*I.NS,-1);
    nLoad.assign(I.N*I.NS,0); pn.assign(Tot*I.N,0); pdist.assign(Tot,0);
    otLoad.assign(I.T*I.D,0); surgLoad.assign(I.U*I.D,0); surgOt.assign(I.U*I.D*I.T,0); surgCnt.assign(I.U*I.D,0);
    cost=0; hard=0; hR=0; hM=0;
    for (int s=0;s<I.NS;s++) for(int r=0;r<I.R;r++){ auto& v=I.nursesIn[s]; if(!v.empty()) setNurse(r,s,v[rnd(v.size())]); }
    for (int o=0;o<I.O;o++) cost += placeRoom(P+o, I.per[P+o].room, 0, +1);
    for (int p=0;p<P;p++) cost += I.w[7]*(!I.mand[p]? 1:0);
    // greedy insertion: mandatory by due, then optionals
    vector<int> ord(P); iota(ord.begin(),ord.end(),0);
    shuffle(ord.begin(),ord.end(),rng);
    stable_sort(ord.begin(),ord.end(),[&](int a,int b){ if(I.mand[a]!=I.mand[b]) return I.mand[a]>I.mand[b]; return I.last[a]<I.last[b];});
    for (int p : ord) {
      ll best = LLONG_MAX; int bd=-1,br=-1,bt=-1;
      for (int d=I.rel[p]; d<=I.last[p]; d++) for (int r : I.compRooms[p]) for (int t=0;t<I.T;t++) {
        if (I.otAvail[t][d]==0) continue;
        ll dl = place(p,d,r,t,+1); place(p,d,r,t,-1);
        dl += (rnd(1000))*0; 
        if (dl<best){best=dl;bd=d;br=r;bt=t;}
      }
      if (bd<0) { // fallback
        bd=I.rel[p]; br=I.compRooms[p][0]; bt=0; best=0;
      }
      if (I.mand[p]) { cost += place(p,bd,br,bt,+1); adm[p]=bd; room[p]=br; ot[p]=bt; }
      else if (best < I.w[7]) { cost += place(p,bd,br,bt,+1) - I.w[7]; adm[p]=bd; room[p]=br; ot[p]=bt; }
    }
  }
  ll fullCost() { // recompute from scratch for verification
    State t; t.rng.seed(1); t.hw=hw; t.hm=hm;
    t.init_empty(); 
    for (int s=0;s<I.NS;s++) for(int r=0;r<I.R;r++) t.setNurse(r,s,nurse[r*I.NS+s]);
    for (int o=0;o<I.O;o++) t.cost += t.placeRoom(I.P+o, I.per[I.P+o].room, 0, +1);
    for (int p=0;p<I.P;p++){ t.cost += t.place(p,adm[p],room[p],ot[p],+1); }
    hardCheck = t.hard;
    return t.cost;
  }
  void loadSol(const vector<int>& a, const vector<int>& rm, const vector<int>& o, const vector<int>& nu) {
    init_empty();
    for (int s=0;s<I.NS;s++) for(int r=0;r<I.R;r++) setNurse(r,s,nu[r*I.NS+s]);
    for (int x=0;x<I.O;x++) cost += placeRoom(I.P+x, I.per[I.P+x].room, 0, +1);
    for (int p=0;p<I.P;p++){ cost += place(p,a[p],rm[p],o[p],+1); adm[p]=a[p]; room[p]=rm[p]; ot[p]=o[p]; }
  }
  ll hardCheck=0;
  void init_empty(){
    int P=I.P, Tot=I.P+I.O;
    adm.assign(P,-1); room.assign(P,-1); ot.assign(P,-1);
    rdCnt.assign(I.R*I.D,0); rdG.assign(I.R*I.D*2,0); rdAge.assign(I.R*I.D*I.A,0); rdList.assign(I.R*I.D,{});
    rsWl.assign(I.R*I.NS,0); rsSk.assign(I.R*I.NS*I.L,0); nurse.assign(I.R*I.NS,-1);
    nLoad.assign(I.N*I.NS,0); pn.assign(Tot*I.N,0); pdist.assign(Tot,0);
    otLoad.assign(I.T*I.D,0); surgLoad.assign(I.U*I.D,0); surgOt.assign(I.U*I.D*I.T,0); surgCnt.assign(I.U*I.D,0);
    cost=0; hard=0; hR=0; hM=0;
  }
};

mutex gmu;
struct Sol;
struct Sol { vector<int> adm, room, ot, nurse; ll cost=LLONG_MAX; ll fh=LLONG_MAX; vector<int> fadm, froom, fot, fnurse; };

chrono::steady_clock::time_point T0;
Sol gbest;
double elapsed(){ return chrono::duration<double>(chrono::steady_clock::now()-T0).count(); }

void runSA(uint64_t seed, double tlim, Sol& best) {
  State st; st.init(seed);
  bool everFeas=false;
  auto save=[&](){ if (st.hard==0) everFeas=true; if (st.hard==0 && st.cost<best.cost){ best.cost=st.cost; best.adm=st.adm; best.room=st.room; best.ot=st.ot; best.nurse=st.nurse; } };
  save();
  double Tstart = TS, Tend = TE;
  double t0 = elapsed(); double dur = tlim - t0; if (dur<=0) return;
  double temp = Tstart; long it=0; int nextSync=0; double syncAt[3]={0.5,0.7,0.85}; vector<pair<int,int>> blk; vector<int> rrList; vector<array<int,4>> rrOld; double pw=1.0;
  vector<int> sched; 
  while (true) {
    if ((it & 255)==0) {
      double e = elapsed(); if (e>=tlim) break;
      double frac=(e-t0)/dur; temp = Tstart*pow(Tend/Tstart, frac); if (!everFeas) temp = FEAST;
      if (nextSync < 3 && frac > syncAt[nextSync]) {
        nextSync++;
        lock_guard<mutex> lk(gmu);
        if (best.cost < gbest.cost) gbest = best;
        else if (gbest.cost < best.cost) {
          ll hw=st.hw, hm=st.hm; st.loadSol(gbest.adm,gbest.room,gbest.ot,gbest.nurse); st.setPen(hw,hm); best.cost=gbest.cost; best.adm=gbest.adm; best.room=gbest.room; best.ot=gbest.ot; best.nurse=gbest.nurse;
        }
      }
      if ((it & 16383)==0) {
        if (st.hard>0) { pw*=1.15; } else { pw/=1.08; }
        pw = max(PWMIN, min(pw, PWMAX));
        st.setPen(max<ll>(2,(ll)(HW*pw)), max<ll>(1,(ll)(HM*pw)));
      }
    }
    it++;
    int mv = st.rnd(100);
    if (mv < 55) { if (st.rnd(100) >= NURSEP) mv = 55 + st.rnd(45); }
    if (RRPM>0 && st.rnd(1000) < RRPM) mv = 60; else if (mv==60) mv = 61;
    ll delta;
    if (mv < 45 - BLK) { // nurse change
      int r=st.rnd(I.R), s=st.rnd(I.NS); auto& v=I.nursesIn[s]; if(v.size()<2) continue;
      if (st.rdCnt[r*I.D+s/I.S]==0) continue;
      int n1=st.nurse[r*I.NS+s];
      int n2;
      if (st.rnd(2)) { // copy nurse from neighbouring shift of same room
        int s2 = s + (st.rnd(2)? 1:-1) * (1 + st.rnd(3));
        if (s2<0||s2>=I.NS) continue; n2 = st.nurse[r*I.NS+s2]; if (n2<0 || I.nmax[n2][s]<0) continue;
      } else n2=v[st.rnd(v.size())];
      if (n1==n2) continue;
      delta = st.setNurse(r,s,n2);
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); } else st.setNurse(r,s,n1);
    } else if (mv < 45 + BLK) { // block nurse assignment
      int r=st.rnd(I.R), s=st.rnd(I.NS); auto& v=I.nursesIn[s]; if(v.size()<2) continue;
      if (st.rdCnt[r*I.D+s/I.S]==0) continue;
      int n2=v[st.rnd(v.size())]; int w = 1+st.rnd(BLW);
      blk.clear(); delta=0;
      for (int s2=max(0,s-w*I.S); s2<=min(I.NS-1,s+w*I.S); s2++) if (I.nmax[n2][s2]>=0 && st.nurse[r*I.NS+s2]!=n2 && st.rdCnt[r*I.D+s2/I.S]>0) { blk.push_back({s2, st.nurse[r*I.NS+s2]}); delta += st.setNurse(r,s2,n2); }
      if (blk.empty()) continue;
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); } else { for (auto& b : blk) st.setNurse(r,b.first,b.second); }
    } else if (mv < 55) { // nurse swap between two rooms same shift
      int r1=st.rnd(I.R), r2=st.rnd(I.R), s=st.rnd(I.NS); if(r1==r2) continue;
      int n1=st.nurse[r1*I.NS+s], n2=st.nurse[r2*I.NS+s]; if(n1==n2) continue;
      delta = st.setNurse(r1,s,n2) + st.setNurse(r2,s,n1);
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); } else { st.setNurse(r1,s,n1); st.setNurse(r2,s,n2);}  
    } else if (mv < 60) { // swap rooms of two patients
      int p1=st.rnd(I.P), p2=st.rnd(I.P); if(p1==p2||st.adm[p1]<0||st.adm[p2]<0||st.room[p1]==st.room[p2]) continue;
      int r1=st.room[p1], r2=st.room[p2];
      auto& c1=I.compRooms[p1]; auto& c2=I.compRooms[p2];
      if (find(c1.begin(),c1.end(),r2)==c1.end() || find(c2.begin(),c2.end(),r1)==c2.end()) continue;
      delta = st.movePatient(p1,st.adm[p1],r2,st.ot[p1]) + st.movePatient(p2,st.adm[p2],r1,st.ot[p2]);
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); } else { st.movePatient(p2,st.adm[p2],r2,st.ot[p2]); st.movePatient(p1,st.adm[p1],r1,st.ot[p1]); }
    } else if (mv == 60) { // ruin & recreate
      int k = 2 + st.rnd(RRK);
      rrList.clear();
      int r0=st.rnd(I.R), d0=st.rnd(I.D);
      for (int x : st.rdList[r0*I.D+d0]) if (x<I.P && rrList.size()<(size_t)k) rrList.push_back(x);
      while ((int)rrList.size()<k) { int x=st.rnd(I.P); if (find(rrList.begin(),rrList.end(),x)==rrList.end()) rrList.push_back(x); }
      rrOld.clear(); delta=0;
      for (int x : rrList) { rrOld.push_back({x,st.adm[x],st.room[x],st.ot[x]}); delta += st.movePatient(x,-1,-1,-1); }
      shuffle(rrList.begin(), rrList.end(), st.rng);
      for (int x : rrList) {
        int bd,br,bt; ll b = st.bestInsert(x,bd,br,bt,temp);
        if (bd>=0 && (I.mand[x] || b < 0)) delta += st.movePatient(x,bd,br,bt);
      }
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); }
      else { for (int x : rrList) st.movePatient(x,-1,-1,-1); for (auto& o : rrOld) st.movePatient(o[0],o[1],o[2],o[3]); }
    } else if (mv < 68) { // swap full slots of two patients
      int p1=st.rnd(I.P), p2=st.rnd(I.P); if(p1==p2) continue;
      int d1=st.adm[p1], r1=st.room[p1], t1=st.ot[p1], d2=st.adm[p2], r2=st.room[p2], t2=st.ot[p2];
      if (d1<0 && d2<0) continue;
      auto ok=[&](int p,int d,int r){ if(d<0) return !I.mand[p]; if(d<I.rel[p]||d>I.last[p]) return false; auto& c=I.compRooms[p]; return find(c.begin(),c.end(),r)!=c.end(); };
      if (!ok(p1,d2,r2) || !ok(p2,d1,r1)) continue;
      delta = st.movePatient(p1,-1,-1,-1) + st.movePatient(p2,d1,r1,t1) + st.movePatient(p1,d2,r2,t2);
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); } else { st.movePatient(p1,-1,-1,-1); st.movePatient(p2,d2,r2,t2); st.movePatient(p1,d1,r1,t1); }
    } else if (mv < 78) { // day move with best room, smart OT
      int p=st.rnd(I.P);
      int od=st.adm[p], orr=st.room[p], ot=st.ot[p];
      int d = I.rel[p]+st.rnd(I.last[p]-I.rel[p]+1);
      if (od>=0 && st.rnd(100)<SHIFTP) { d = od + (st.rnd(2)?1:-1); if (d<I.rel[p]||d>I.last[p]) continue; }
      if (d==od) continue;
      int u=I.surg[p]; int t=-1;
      { int cnt=0; for(int x=0;x<I.T;x++) if (st.surgOt[(u*I.D+d)*I.T+x]>0 && x!=ot) { cnt++; if(st.rnd(cnt)==0) t=x; } }
      if (t<0 || st.rnd(4)==0) { int cnt=0; for(int x=0;x<I.T;x++) if (st.otLoad[x*I.D+d]>0) { cnt++; if(st.rnd(cnt)==0) t=x; } }
      if (t<0 || st.rnd(4)==0) t=st.rnd(I.T);
      if (I.otAvail[t][d]==0) continue;
      ll d0 = st.movePatient(p,-1,-1,-1);
      ll bestd=LLONG_MAX; int br=-1;
      for (int r : I.compRooms[p]) { ll x = st.movePatient(p,d,r,t); st.movePatient(p,-1,-1,-1); x += (ll)(st.rnd(3)); if (x<bestd){bestd=x;br=r;} }
      delta = d0 + st.movePatient(p,d,br,t);
      int q=-1, qd=-1, qr=-1, qt=-1;
      if (st.surgLoad[u*I.D+d] > I.surgMax[u][d] && st.rnd(2)) {
        int cnt=0; for (int x=0;x<I.P;x++) if (x!=p && !I.mand[x] && st.adm[x]==d && I.surg[x]==u) { cnt++; if (st.rnd(cnt)==0) q=x; }
        if (q>=0) { qd=st.adm[q]; qr=st.room[q]; qt=st.ot[q]; delta += st.movePatient(q,-1,-1,-1); }
      }
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); } else { st.movePatient(p,od,orr,ot); if(q>=0) st.movePatient(q,qd,qr,qt); }
    } else { // patient move
      int p=st.rnd(I.P);
      int od=st.adm[p], orr=st.room[p], ot=st.ot[p];
      int d=od, r=orr, t=ot;
      int k = st.rnd(10);
      if (od<0) { // schedule
        d = I.rel[p]+st.rnd(I.last[p]-I.rel[p]+1); r = I.compRooms[p][st.rnd(I.compRooms[p].size())]; t=st.rnd(I.T);
      } else if (k<3) { r = I.compRooms[p][st.rnd(I.compRooms[p].size())]; }
      else if (k<5) { // ot change: prefer an OT the surgeon uses that day
        t=st.rnd(I.T);
      } else if (k<9) { d = I.rel[p]+st.rnd(I.last[p]-I.rel[p]+1); if (st.rnd(2)) r = I.compRooms[p][st.rnd(I.compRooms[p].size())]; if (st.rnd(2)) t=st.rnd(I.T); }
      else { if (!I.mand[p]) d=-1; else continue; }
      if (d>=0 && I.otAvail[t][d]==0) continue;
      if (d==od && r==orr && t==ot) continue;
      delta = st.movePatient(p,d,r,t);
      if (delta<=0 || st.rnd01() < exp(-delta/temp)) { save(); } else st.movePatient(p,od,orr,ot);
    }
  }
  if (st.hard < best.fh) { best.fh=st.hard; best.fadm=st.adm; best.froom=st.room; best.fot=st.ot; best.fnurse=st.nurse; }
  ll fc = st.fullCost();
  fprintf(stderr,"seed %llu iters %ld cost %lld hard %lld check %lld/%lld best %lld\n",(unsigned long long)seed,it,st.cost,st.hard,fc,st.hardCheck,best.cost);
}

void writeSol(const Sol& so, const string& f) {
  json j; j["patients"]=json::array();
  for (int p=0;p<I.P;p++){ json q; q["id"]=I.per[p].id;
    if (so.adm[p]<0) q["admission_day"]="none"; else { q["admission_day"]=so.adm[p]; q["room"]=I.roomId[so.room[p]]; q["operating_theater"]=I.otId[so.ot[p]]; }
    j["patients"].push_back(q); }
  j["nurses"]=json::array();
  for (int n=0;n<I.N;n++){ json q; q["id"]=I.nurseId[n]; q["assignments"]=json::array();
    for (int s=0;s<I.NS;s++) if (I.nmax[n][s]>=0) { json a; a["day"]=s/I.S; a["shift"]=I.shiftNames[s%I.S]; a["rooms"]=json::array();
      for (int r=0;r<I.R;r++) if (so.nurse[r*I.NS+s]==n) a["rooms"].push_back(I.roomId[r]);
      q["assignments"].push_back(a);} 
    j["nurses"].push_back(q);}
  ofstream o(f); o<<j.dump(1);
}

int main(int argc, char** argv) {
  T0 = chrono::steady_clock::now();
  if (argc<5){ fprintf(stderr,"usage\n"); return 1; }
  I.load(argv[1]); HW=envd("HW",HW); HM=envd("HM",HM); TS=envd("TS",TS); TE=envd("TE",TE); NURSEP=envd("NURSEP",NURSEP); BLK=envd("BLK",BLK); BLW=envd("BLW",BLW); RRPM=envd("RRPM",RRPM); RRK=envd("RRK",RRK); PWMIN=envd("PWMIN",PWMIN); SHIFTP=envd("SHIFTP",SHIFTP); FEAST=envd("FEAST",FEAST); PWMAX=envd("PWMAX",PWMAX); double tl = atof(argv[3]); uint64_t seed = atoll(argv[4]);
  double lim = max(0.5, tl - max(1.0, tl*0.01) - 0.5);
  int NT=4; vector<Sol> res(NT); vector<thread> th;
  for (int k=0;k<NT;k++) th.emplace_back([&,k](){ runSA(seed*1000+k+1, lim, res[k]); });
  for (auto& t:th) t.join();
  int bi=0; for(int k=1;k<NT;k++) if(res[k].cost<res[bi].cost) bi=k;
  if (res[bi].cost==LLONG_MAX) { fprintf(stderr,"no feasible\n"); int b=0; for(int k=1;k<NT;k++) if(res[k].fh<res[b].fh) b=k; Sol x=res[b]; x.adm=x.fadm; x.room=x.froom; x.ot=x.fot; x.nurse=x.fnurse; writeSol(x,argv[2]); }
  else { fprintf(stderr,"best %lld\n",res[bi].cost); writeSol(res[bi],argv[2]); }
}
