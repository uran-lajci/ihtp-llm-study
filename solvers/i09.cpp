// IHTP solver: greedy construction + multi-threaded simulated annealing
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

struct Instance {
  int D, S, SPD, R, N, T, U, P, O, G, K;
  vector<string> shiftNames, roomIds, nurseIds, otIds, surgIds, patIds, occIds;
  int W[8];
  // patients+occupants share arrays: index 0..P-1 patients, P..P+O-1 occupants
  vector<int> mand, gender, age, los, rel, due, dur, surg, occRoom;
  vector<vector<int>> wl, sk;            // per shift relative to admission
  vector<vector<char>> roomOk;           // patient x room
  vector<vector<int>> okRooms;
  vector<int> cap;
  vector<int> nskill;
  vector<vector<int>> nmax;              // nurse x shift, -1 if not working
  vector<vector<int>> shiftNurses;       // shift -> nurses
  vector<vector<int>> otAvail, surgMax;  // [t][d], [u][d]
  void load(const string& fn) {
    ifstream is(fn); json j; is >> j;
    D = j["days"]; SPD = j["shift_types"].size(); S = D * SPD; K = j["skill_levels"];
    for (auto& x : j["shift_types"]) shiftNames.push_back(x);
    map<string,int> ageIdx; G = 0; for (auto& x : j["age_groups"]) ageIdx[x] = G++;
    auto& w = j["weights"];
    W[0]=w["room_mixed_age"]; W[1]=w["room_nurse_skill"]; W[2]=w["continuity_of_care"]; W[3]=w["nurse_eccessive_workload"];
    W[4]=w["open_operating_theater"]; W[5]=w["surgeon_transfer"]; W[6]=w["patient_delay"]; W[7]=w["unscheduled_optional"]; if(getenv("WDELAY")) W[6]=atoi(getenv("WDELAY"));
    map<string,int> roomIdx, surgIdx, shiftIdx;
    for (int i=0;i<SPD;i++) shiftIdx[shiftNames[i]]=i;
    R = j["rooms"].size();
    for (int i=0;i<R;i++){ roomIds.push_back(j["rooms"][i]["id"]); roomIdx[roomIds[i]]=i; cap.push_back(j["rooms"][i]["capacity"]); }
    U = j["surgeons"].size();
    for (int i=0;i<U;i++){ surgIds.push_back(j["surgeons"][i]["id"]); surgIdx[surgIds[i]]=i; surgMax.push_back(j["surgeons"][i]["max_surgery_time"].get<vector<int>>()); }
    T = j["operating_theaters"].size();
    for (int i=0;i<T;i++){ otIds.push_back(j["operating_theaters"][i]["id"]); otAvail.push_back(j["operating_theaters"][i]["availability"].get<vector<int>>()); }
    P = j["patients"].size(); O = j["occupants"].size();
    int PO = P + O;
    mand.assign(PO,0); gender.assign(PO,0); age.assign(PO,0); los.assign(PO,0); rel.assign(PO,0); due.assign(PO,0); dur.assign(PO,0); surg.assign(PO,0); occRoom.assign(PO,-1);
    wl.resize(PO); sk.resize(PO); roomOk.assign(PO, vector<char>(R,1)); okRooms.resize(PO);
    for (int p=0;p<P;p++){
      auto& q = j["patients"][p];
      patIds.push_back(q["id"]); mand[p]=q["mandatory"]; gender[p]= (q["gender"]=="A")?0:1; age[p]=ageIdx[q["age_group"]];
      los[p]=q["length_of_stay"]; rel[p]=q["surgery_release_day"]; due[p]= mand[p]? (int)q["surgery_due_day"] : D-1;
      if (due[p] > D-1) due[p] = D-1;
      dur[p]=q["surgery_duration"]; surg[p]=surgIdx[q["surgeon_id"]];
      if (q.contains("incompatible_room_ids") && !q["incompatible_room_ids"].is_null()) for (auto& x : q["incompatible_room_ids"]) roomOk[p][roomIdx[x]]=0;
      for (int r=0;r<R;r++) if (roomOk[p][r]) okRooms[p].push_back(r);
      wl[p]=q["workload_produced"].get<vector<int>>(); sk[p]=q["skill_level_required"].get<vector<int>>();
    }
    for (int o=0;o<O;o++){
      auto& q = j["occupants"][o]; int i=P+o;
      occIds.push_back(q["id"]); gender[i]=(q["gender"]=="A")?0:1; age[i]=ageIdx[q["age_group"]]; los[i]=q["length_of_stay"];
      occRoom[i]=roomIdx[q["room_id"]]; wl[i]=q["workload_produced"].get<vector<int>>(); sk[i]=q["skill_level_required"].get<vector<int>>();
    }
    N = j["nurses"].size(); nmax.assign(N, vector<int>(S,-1)); shiftNurses.resize(S);
    for (int n=0;n<N;n++){
      auto& q=j["nurses"][n]; nurseIds.push_back(q["id"]); nskill.push_back(q["skill_level"]);
      for (auto& ws : q["working_shifts"]) { int s = (int)ws["day"]*SPD + shiftIdx[ws["shift"]]; nmax[n][s]=ws["max_load"]; }
    }
    for (int s=0;s<S;s++) for (int n=0;n<N;n++) if (nmax[n][s]>=0) shiftNurses[s].push_back(n);
  }
};

const ll MANDPEN = 1000000;

struct State {
  const Instance* in;
  int D,S,SPD,R,N,T,U,P,PO,G;
  vector<int> adm, room, ot;               // per patient (-1 unscheduled)
  vector<int> rdCount, rdGen, rdAge;       // [r*D+d], [..*2+g], [..*G+a]
  vector<vector<int>> rdList;              // patients in room-day
  vector<int> rsLoad, rsNurse;             // [r*S+s]
  vector<int> nsLoad;                      // [n*S+s]
  vector<int> pnc;                         // [p*N+n]
  vector<int> pdist;
  vector<int> otLoad, sgLoad, sgOt;        // [t*D+d], [u*D+d], [(u*D+d)*T+t]
  vector<int> sgOtDistinct;                // [u*D+d]
  ll cost = 0; bool sur=false; const vector<vector<int>>* clb=nullptr;
  struct Op { int type, a, b, c, d; }; // type0: patient p was at (b,c,d) (-1 if none) ; type1: nurse rs a had b
  vector<Op> log; bool logging=false;

  void init(const Instance& I, bool surrogate=false, const vector<vector<int>>* lb=nullptr) {
    sur=surrogate; clb=lb;
    in=&I; D=I.D; S=I.S; SPD=I.SPD; R=I.R; N=I.N; T=I.T; U=I.U; P=I.P; PO=I.P+I.O; G=I.G;
    adm.assign(P,-1); room.assign(P,-1); ot.assign(P,-1);
    rdCount.assign(R*D,0); rdGen.assign(R*D*2,0); rdAge.assign(R*D*G,0); rdList.assign(R*D,{});
    rsLoad.assign(R*S,0); rsNurse.assign(R*S,-1); nsLoad.assign(N*S,0); pnc.assign(PO*N,0); pdist.assign(PO,0);
    otLoad.assign(T*D,0); sgLoad.assign(U*D,0); sgOt.assign(U*D*T,0); sgOtDistinct.assign(U*D,0);
    cost = 0;
    for (int p=0;p<P;p++) cost += I.mand[p] ? MANDPEN : I.W[7];
    // assign random nurses to every room shift
    mt19937 rng(1);
    for (int r=0;r<R;r++) for (int s=0;s<S;s++) {
      auto& v = I.shiftNurses[s]; if (!v.empty()) rsNurse[r*S+s] = v[rng()%v.size()];
    }
    for (int o=I.P;o<PO;o++) addStay(o, 0, I.occRoom[o], +1);
  }
  inline int ageCost(int idx) const { // idx = r*D+d
    int mn=-1,mx=-1; const int* a=&rdAge[idx*G];
    for (int g=0;g<G;g++) if (a[g]) { if (mn<0) mn=g; mx=g; }
    return mn<0?0:mx-mn;
  }
  inline int excess(int n,int s,int load) const { int m=in->nmax[n][s]; return load>m? load-m:0; }
  inline int skillPen(int q,int rel,int n) const { if(n<0) return 0; int x=in->sk[q][rel]-in->nskill[n]; return x>0?x:0; }
  // add (+1) or remove (-1) stay of q (patient or occupant) at admission a in room r; updates costs (except OT/delay/unsched)
  void addStay(int q,int a,int r,int sign) {
    const Instance& I=*in; int end=min(D,a+I.los[q]);
    ll dc=0;
    int distBefore = pdist[q];
    for (int d=a; d<end; d++) {
      int idx=r*D+d;
      int ab=ageCost(idx);
      rdCount[idx]+=sign; rdGen[idx*2+I.gender[q]]+=sign; rdAge[idx*G+I.age[q]]+=sign;
      if (sign>0) rdList[idx].push_back(q); else { auto& v=rdList[idx]; for (size_t k=0;k<v.size();k++) if(v[k]==q){v[k]=v.back();v.pop_back();break;} }
      dc += (ll)I.W[0]*(ageCost(idx)-ab);
      if (sur) continue;
      for (int k=0;k<SPD;k++) {
        int s=d*SPD+k, rl=s-a*SPD; int n=rsNurse[r*S+s];
        int w=I.wl[q][rl]*sign;
        rsLoad[r*S+s]+=w;
        if (n>=0) {
          int& L=nsLoad[n*S+s]; int eb=excess(n,s,L); L+=w; dc += (ll)I.W[3]*(excess(n,s,L)-eb);
          dc += (ll)I.W[1]*skillPen(q,rl,n)*sign;
          int& c=pnc[q*N+n]; if (sign>0){ if(c==0) pdist[q]++; c++; } else { c--; if(c==0) pdist[q]--; }
        }
      }
    }
    dc += (ll)I.W[2]*(pdist[q]-distBefore);
    cost += dc;
  }
  bool canInsert(int p,int a,int r,int t) const {
    const Instance& I=*in;
    if (!I.roomOk[p][r]) return false;
    if (a<I.rel[p] || a>I.due[p]) return false;
    if (otLoad[t*D+a]+I.dur[p] > I.otAvail[t][a]) return false;
    int u=I.surg[p]; if (sgLoad[u*D+a]+I.dur[p] > I.surgMax[u][a]) return false;
    int end=min(D,a+I.los[p]); int og=1-I.gender[p];
    for (int d=a; d<end; d++) { int idx=r*D+d; if (rdCount[idx]>=I.cap[r] || rdGen[idx*2+og]>0) return false; }
    return true;
  }
  void otChange(int p,int a,int t,int sign) {
    const Instance& I=*in; ll dc=0;
    int& L=otLoad[t*D+a]; bool ob=L>0; L+=sign*I.dur[p]; dc += (ll)I.W[4]*((L>0)-ob);
    int u=I.surg[p]; sgLoad[u*D+a]+=sign*I.dur[p];
    int& c=sgOt[(u*D+a)*T+t]; int& dist=sgOtDistinct[u*D+a];
    int tb = dist>0?dist-1:0;
    if (sign>0){ if(c==0) dist++; c++; } else { c--; if(c==0) dist--; }
    int ta = dist>0?dist-1:0;
    dc += (ll)I.W[5]*(ta-tb);
    cost += dc;
  }
  void insert(int p,int a,int r,int t) {
    const Instance& I=*in;
    if (logging) log.push_back({0,p,-1,-1,-1});
    adm[p]=a; room[p]=r; ot[p]=t;
    addStay(p,a,r,+1); otChange(p,a,t,+1); if (sur) cost += (ll)I.W[2]*(*clb)[p][a];
    cost += (ll)I.W[6]*(a-I.rel[p]);
    cost -= I.mand[p]? MANDPEN : I.W[7];
  }
  void remove(int p) {
    const Instance& I=*in; int a=adm[p], r=room[p], t=ot[p];
    if (logging) log.push_back({0,p,a,r,t});
    addStay(p,a,r,-1); otChange(p,a,t,-1); if (sur) cost -= (ll)I.W[2]*(*clb)[p][a];
    cost -= (ll)I.W[6]*(a-I.rel[p]);
    cost += I.mand[p]? MANDPEN : I.W[7];
    adm[p]=-1; room[p]=-1; ot[p]=-1;
  }
  void setNurse(int r,int s,int n2) {
    const Instance& I=*in; int n1=rsNurse[r*S+s]; if (n1==n2) return;
    if (logging) log.push_back({1,r*S+s,n1,0,0});
    ll dc=0; int d=s/SPD; int L=rsLoad[r*S+s];
    if (n1>=0){ int& l=nsLoad[n1*S+s]; int eb=excess(n1,s,l); l-=L; dc+=(ll)I.W[3]*(excess(n1,s,l)-eb); }
    if (n2>=0){ int& l=nsLoad[n2*S+s]; int eb=excess(n2,s,l); l+=L; dc+=(ll)I.W[3]*(excess(n2,s,l)-eb); }
    for (int q : rdList[r*D+d]) {
      int a = q<P? adm[q] : 0; int rl=s-a*SPD;
      dc += (ll)I.W[1]*(skillPen(q,rl,n2)-skillPen(q,rl,n1));
      if (n1>=0){ int& c=pnc[q*N+n1]; c--; if(c==0){pdist[q]--; dc-=I.W[2];} }
      if (n2>=0){ int& c=pnc[q*N+n2]; if(c==0){pdist[q]++; dc+=I.W[2];} c++; }
    }
    rsNurse[r*S+s]=n2;
    cost+=dc;
  }
  void begin(){ log.clear(); logging=true; }
  void commit(){ logging=false; log.clear(); }
  void rollback(){
    logging=false;
    for (int i=(int)log.size()-1;i>=0;i--){
      auto& o=log[i];
      if (o.type==0){ int p=o.a; if (adm[p]>=0) remove(p); if (o.b>=0) insert(p,o.b,o.c,o.d); }
      else setNurse(o.a/S, o.a%S, o.b);
    }
    log.clear();
  }
  ll fullCost() const { // recompute from scratch for verification
    const Instance& I=*in; ll c=0;
    for (int r=0;r<R;r++) for (int d=0;d<D;d++) c+= (ll)I.W[0]*ageCost(r*D+d);
    for (int r=0;r<R;r++) for (int s=0;s<S;s++){ int d=s/SPD; int n=rsNurse[r*S+s]; for(int q:rdList[r*D+d]){int a=q<P?adm[q]:0; c+=(ll)I.W[1]*skillPen(q,s-a*SPD,n);} }
    for (int q=0;q<PO;q++){ set<int> st; if(q<P && adm[q]<0) continue; int a=q<P?adm[q]:0; int r=q<P?room[q]:I.occRoom[q];
      for(int s=a*SPD;s<min(D,a+I.los[q])*SPD;s++) st.insert(rsNurse[r*S+s]); c+=(ll)I.W[2]*st.size(); }
    for (int n=0;n<N;n++) for(int s=0;s<S;s++) if(I.nmax[n][s]>=0){ int l=0; for(int r=0;r<R;r++) if(rsNurse[r*S+s]==n) l+=rsLoad[r*S+s]; c+=(ll)I.W[3]*max(0,l-I.nmax[n][s]); }
    for (int t=0;t<T;t++) for(int d=0;d<D;d++) if(otLoad[t*D+d]>0) c+=I.W[4];
    for (int u=0;u<U;u++) for(int d=0;d<D;d++){ int k=0; for(int t=0;t<T;t++) if(sgOt[(u*D+d)*T+t]>0)k++; if(k>1)c+=(ll)I.W[5]*(k-1); }
    for (int p=0;p<P;p++){ if(adm[p]>=0) c+=(ll)I.W[6]*(adm[p]-I.rel[p]); else c+= I.mand[p]?MANDPEN:I.W[7]; }
    return c;
  }
  bool feasible() const { for(int p=0;p<P;p++) if(in->mand[p]&&adm[p]<0) return false; return true; }
};

struct Sol { vector<int> adm, room, ot, rsNurse; ll cost=LLONG_MAX; };

void writeSol(const Instance& I, const Sol& s, const string& fn) {
  json j; j["patients"]=json::array();
  for (int p=0;p<I.P;p++){ json q; q["id"]=I.patIds[p];
    if (s.adm[p]<0) q["admission_day"]="none"; else { q["admission_day"]=s.adm[p]; q["room"]=I.roomIds[s.room[p]]; q["operating_theater"]=I.otIds[s.ot[p]]; }
    j["patients"].push_back(q); }
  // room-day occupancy
  vector<int> occ(I.R*I.D,0);
  for (int p=0;p<I.P;p++) if(s.adm[p]>=0) for(int d=s.adm[p]; d<min(I.D,s.adm[p]+I.los[p]); d++) occ[s.room[p]*I.D+d]=1;
  for (int o=I.P;o<I.P+I.O;o++) for(int d=0;d<min(I.D,I.los[o]);d++) occ[I.occRoom[o]*I.D+d]=1;
  j["nurses"]=json::array();
  for (int n=0;n<I.N;n++){ json q; q["id"]=I.nurseIds[n]; q["assignments"]=json::array();
    for (int sh=0;sh<I.S;sh++) if (I.nmax[n][sh]>=0){ json a; a["day"]=sh/I.SPD; a["shift"]=I.shiftNames[sh%I.SPD]; a["rooms"]=json::array();
      for (int r=0;r<I.R;r++) if (s.rsNurse[r*I.S+sh]==n && occ[r*I.D+sh/I.SPD]) a["rooms"].push_back(I.roomIds[r]);
      q["assignments"].push_back(a); }
    j["nurses"].push_back(q); }
  ofstream os(fn); os << j.dump(1) << endl;
}

using Clock = chrono::steady_clock;

struct Solver {
  const Instance& I; State st; mt19937_64 rng; Sol best;
  Clock::time_point deadline;
  Solver(const Instance& in, uint64_t seed, Clock::time_point dl): I(in), rng(seed), deadline(dl) { st.init(I); }
  int rnd(int n){ return (int)(rng()%(uint64_t)n); }
  double urand(){ return (rng()>>11)*(1.0/9007199254740992.0); }
  void saveBest(){ if (!st.sur && st.feasible() && st.cost<best.cost){ best.cost=st.cost; best.adm=st.adm; best.room=st.room; best.ot=st.ot; best.rsNurse=st.rsNurse; } }
  void construct() {
    vector<int> ord(I.P); iota(ord.begin(),ord.end(),0);
    shuffle(ord.begin(),ord.end(),rng);
    stable_sort(ord.begin(),ord.end(),[&](int a,int b){ if(I.mand[a]!=I.mand[b]) return I.mand[a]>I.mand[b]; int sa=I.due[a]-I.rel[a], sb=I.due[b]-I.rel[b]; if(sa!=sb) return sa<sb; return I.dur[a]+I.los[a]*60>I.dur[b]+I.los[b]*60; });
    for (int p : ord) {
      ll bc=LLONG_MAX; int ba=-1,br=-1,bt=-1;
      for (int a=I.rel[p]; a<=I.due[p]; a++) for (int r : I.okRooms[p]) for (int t=0;t<I.T;t++) {
        if (!st.canInsert(p,a,r,t)) continue;
        ll c0=st.cost; st.insert(p,a,r,t); ll dc=st.cost-c0; st.remove(p);
        dc += rnd(3);
        if (dc<bc){bc=dc;ba=a;br=r;bt=t;}
      }
      if (ba>=0 && (I.mand[p] || bc<0)) st.insert(p,ba,br,bt);
    }
  }
  // moves
  bool randomPlace(int p,int& a,int& r,int& t,int tries=20){
    for (int k=0;k<tries;k++){ a=I.rel[p]+rnd(I.due[p]-I.rel[p]+1); r=I.okRooms[p][rnd(I.okRooms[p].size())]; t=rnd(I.T); if (st.canInsert(p,a,r,t)) return true; }
    return false;
  }
  bool movePatient(){
    int p=rnd(I.P);
    if (st.adm[p]<0){ int a,r,t; if(!randomPlace(p,a,r,t)) return false; st.insert(p,a,r,t); return true; }
    int a0=st.adm[p], r0=st.room[p], t0=st.ot[p];
    int m=rnd(10);
    if (m==0 && !I.mand[p]) { st.remove(p); return true; }
    st.remove(p);
    int a=a0,r=r0,t=t0;
    for (int k=0;k<10;k++){
      a=a0;r=r0;t=t0; int mm=rnd(5);
      if (mm==0) t=rnd(I.T);
      else if (mm==1) r=I.okRooms[p][rnd(I.okRooms[p].size())];
      else if (mm==2) { a=a0+(rnd(2)?1:-1); }
      else if (mm==3) { a=I.rel[p]+rnd(I.due[p]-I.rel[p]+1); }
      else { a=I.rel[p]+rnd(I.due[p]-I.rel[p]+1); r=I.okRooms[p][rnd(I.okRooms[p].size())]; t=rnd(I.T); }
      if (a<0||a>=I.D) continue;
      if (a!=a0 && mm!=0 && mm!=4) { // try to keep a surgeon-consistent OT: pick ot used by surgeon that day if any
        int u=I.surg[p]; for(int tt=0;tt<I.T;tt++) if (st.sgOt[(u*I.D+a)*I.T+tt]>0 && rnd(2)) { t=tt; break; }
      }
      if (st.canInsert(p,a,r,t)) { st.insert(p,a,r,t); return true; }
    }
    st.insert(p,a0,r0,t0); return false;
  }
  bool swapPatients(){
    int p=rnd(I.P), q=rnd(I.P); if (p==q || st.adm[p]<0) return false;
    if (st.adm[q]<0) { // replace scheduled p by unscheduled q
      if (I.mand[p]) return false;
      int a=st.adm[p], r=st.room[p], t=st.ot[p]; st.remove(p);
      int a2=a; if (a2<I.rel[q]) a2=I.rel[q]; if (a2>I.due[q]) a2=I.due[q];
      if (st.canInsert(q,a2,r,t)) { st.insert(q,a2,r,t); return true; }
      int b,rr,tt; if (randomPlace(q,b,rr,tt,10)) { st.insert(q,b,rr,tt); return true; }
      return false;
    }
    int ap=st.adm[p], rp=st.room[p], tp=st.ot[p], aq=st.adm[q], rq=st.room[q], tq=st.ot[q];
    st.remove(p); st.remove(q);
    int m=rnd(2);
    int np_a = m? aq: ap, nq_a = m? ap: aq;
    int np_t = m? tq: tp, nq_t = m? tp: tq;
    if (st.canInsert(p,np_a,rq,np_t)) { st.insert(p,np_a,rq,np_t); if (st.canInsert(q,nq_a,rp,nq_t)) { st.insert(q,nq_a,rp,nq_t); return true; } }
    return false; // rollback restores
  }
  bool nurseChange(){
    int r=rnd(I.R), s=rnd(I.S); if (st.rdCount[r*I.D+s/I.SPD]==0) return false;
    auto& v=I.shiftNurses[s]; if (v.size()<2) return false;
    int n=v[rnd(v.size())]; if (n==st.rsNurse[r*I.S+s]) return false;
    st.setNurse(r,s,n);
    if (rnd(2)) { // extend block along same room, any following/preceding shifts where n works
      int len=1+rnd(6);
      for (int s2=s+1; s2<I.S && len>0; s2++) { if (I.nmax[n][s2]>=0) { if (st.rdCount[r*I.D+s2/I.SPD]==0) break; st.setNurse(r,s2,n); len--; } }
      len=rnd(4);
      for (int s2=s-1; s2>=0 && len>0; s2--) { if (I.nmax[n][s2]>=0) { if (st.rdCount[r*I.D+s2/I.SPD]==0) break; st.setNurse(r,s2,n); len--; } }
    }
    return true;
  }
  bool nurseSwap(){
    int s=rnd(I.S); int r1=rnd(I.R), r2=rnd(I.R); if (r1==r2) return false;
    int n1=st.rsNurse[r1*I.S+s], n2=st.rsNurse[r2*I.S+s]; if (n1==n2) return false;
    if (st.rdCount[r1*I.D+s/I.SPD]==0 && st.rdCount[r2*I.D+s/I.SPD]==0) return false;
    st.setNurse(r1,s,n2); st.setNurse(r2,s,n1); return true;
  }
  bool otOk(int p,int a,int t){ return st.otLoad[t*I.D+a]+I.dur[p] <= I.otAvail[t][a] && st.sgLoad[I.surg[p]*I.D+a]+I.dur[p] <= I.surgMax[I.surg[p]][a]; }
  int pickOt(int p,int a){ int u=I.surg[p]; int off=rnd(I.T);
    for(int k=0;k<I.T;k++){int t=(k+off)%I.T; if(st.sgOt[(u*I.D+a)*I.T+t]>0 && otOk(p,a,t)) return t;}
    for(int k=0;k<I.T;k++){int t=(k+off)%I.T; if(st.otLoad[t*I.D+a]>0 && otOk(p,a,t)) return t;}
    for(int k=0;k<I.T;k++){int t=(k+off)%I.T; if(otOk(p,a,t)) return t;}
    return -1; }
  bool bestReinsert(int q,int a0,int r0){
    ll bc=LLONG_MAX; int ba=-1,br=-1,bt=-1;
    auto tryp=[&](int a,int r){ if(a<I.rel[q]||a>I.due[q]||!I.roomOk[q][r]) return; int t=pickOt(q,a); if(t<0) return; if(!st.canInsert(q,a,r,t)) return;
      bool lg=st.logging; st.logging=false; ll c0=st.cost; st.insert(q,a,r,t); ll dc=st.cost-c0; st.remove(q); st.logging=lg; if(dc<bc){bc=dc;ba=a;br=r;bt=t;} };
    for (int k=0;k<12;k++){
      int a,r;
      if (k<4) { a=a0+rnd(5)-2; r=r0; }
      else if (k<8) { a=a0+rnd(3)-1; r=I.okRooms[q][rnd(I.okRooms[q].size())]; }
      else { a=I.rel[q]+rnd(I.due[q]-I.rel[q]+1); r=I.okRooms[q][rnd(I.okRooms[q].size())]; }
      tryp(a,r);
    }
    if (ba<0) return true;
    if (!I.mand[q] && bc>0 && false) return true;
    st.insert(q,ba,br,bt); return true;
  }
  bool ejectMove(){
    int p=rnd(I.P);
    if (st.cost>=MANDPEN && rnd(2)) { vector<int> c; for(int q=0;q<I.P;q++) if(I.mand[q]&&st.adm[q]<0) c.push_back(q); if(!c.empty()) p=c[rnd(c.size())]; }
    int ejLim = (I.mand[p] && st.adm[p]<0) ? 10 : 4;
    int a0=st.adm[p], r0=st.room[p];
    int a = (a0>=0 && rnd(2)) ? a0 - 1 - rnd(3) : I.rel[p]+rnd(I.due[p]-I.rel[p]+1);
    if (a<I.rel[p]||a>I.due[p]) return false;
    int r = I.okRooms[p][rnd(I.okRooms[p].size())];
    if (a0>=0) st.remove(p);
    int t=pickOt(p,a);
    vector<int> ej;
    if (t<0) {
      if (!(I.mand[p] && a0<0) && rnd(4)) return false;
      t=rnd(I.T); int u=I.surg[p];
      if (I.dur[p]>I.otAvail[t][a] || I.dur[p]>I.surgMax[u][a]) return false;
      vector<int> c;
      for (int q=0;q<I.P;q++) if (st.adm[q]==a && (st.ot[q]==t || I.surg[q]==u)) c.push_back(q);
      shuffle(c.begin(),c.end(),rng);
      for (int q: c) { if (otOk(p,a,t)) break; if (st.ot[q]==t && st.otLoad[t*I.D+a]+I.dur[p]>I.otAvail[t][a]) { ej.push_back(q); st.remove(q); }
        else if (I.surg[q]==u && st.sgLoad[u*I.D+a]+I.dur[p]>I.surgMax[u][a]) { ej.push_back(q); st.remove(q); } }
      if (!otOk(p,a,t)) return false;
    }
    int end=min(I.D,a+I.los[p]); int og=1-I.gender[p];
    for (int d=a; d<end; d++){
      int idx=r*I.D+d;
      // gender conflicts
      if (st.rdGen[idx*2+og]>0){ for(int q: st.rdList[idx]) if (I.gender[q]==og){ if(q>=I.P) return false; if(find(ej.begin(),ej.end(),q)==ej.end()) ej.push_back(q);} }
      for (int q: ej) if (st.adm[q]>=0) {} 
      for (int q: vector<int>(ej)) if (st.adm[q]>=0) st.remove(q);
      while (st.rdCount[idx]>=I.cap[r]) {
        vector<int> c; for(int q: st.rdList[idx]) if(q<I.P) c.push_back(q);
        if (c.empty()) return false;
        int q=c[rnd(c.size())]; ej.push_back(q); st.remove(q);
      }
      if ((int)ej.size()>ejLim) return false;
    }
    if (!st.canInsert(p,a,r,t)) return false;
    st.insert(p,a,r,t);
    for (int q: ej) if (st.adm[q]<0) { int oa=a0>=0?a0:a, orr=a0>=0?r0:r; if(!bestReinsert(q,oa,orr)) return false; }
    return true;
  }
  bool nurseTailSwap(){
    int r1=rnd(I.R), r2=rnd(I.R); if (r1==r2) return false;
    int d1=rnd(I.D); int len=1+rnd(rnd(2)? 3 : I.D); int d2=min(I.D-1,d1+len-1);
    int k=rnd(I.SPD+1); bool any=false;
    for (int d=d1; d<=d2; d++) {
      if (st.rdCount[r1*I.D+d]==0 && st.rdCount[r2*I.D+d]==0) continue;
      for (int kk=0;kk<I.SPD;kk++) { if (k<I.SPD && kk!=k) continue; int s=d*I.SPD+kk;
        int n1=st.rsNurse[r1*I.S+s], n2=st.rsNurse[r2*I.S+s]; if(n1==n2) continue;
        st.setNurse(r1,s,n2); st.setNurse(r2,s,n1); any=true; }
    }
    return any;
  }
  vector<vector<int>> clb;
  void computeLB(){
    clb.assign(I.P, vector<int>(I.D,0));
    for (int p=0;p<I.P;p++) for (int a=0;a<I.D;a++){
      int end=min(I.D,a+I.los[p]); int tot=0;
      for (int k=0;k<I.SPD;k++){ int d=a;
        while (d<end){ int best=0; for(int n: I.shiftNurses[d*I.SPD+k]){ int e=d; while(e<end && I.nmax[n][e*I.SPD+k]>=0) e++; best=max(best,e-d);} d+=max(best,1); tot++; }
      }
      clb[p][a]=tot;
    }
  }
  void run(double T0, double T1) {
    double ph1 = getenv("PH1")?atof(getenv("PH1")):((tid%2==1)?0.3:0.0);
    auto start0=Clock::now(); double total0=chrono::duration<double>(deadline-start0).count();
    if (ph1<=0) { construct(); if (st.feasible()) {
      double rs=getenv("RS")?atof(getenv("RS")):0.0;
      if (rs<=0) { anneal(T0,T1,false); return; }
      auto dl=deadline; deadline=start0+chrono::milliseconds((ll)(total0*(1-rs)*1000));
      anneal(T0,T1,false); deadline=dl;
      st.init(I); for(int p=0;p<I.P;p++) if(best.adm[p]>=0) st.insert(p,best.adm[p],best.room[p],best.ot[p]);
      for(int k=0;k<I.R*I.S;k++) st.setNurse(k/I.S,k%I.S,best.rsNurse[k]);
      anneal(4,T1,false); return; } ph1=0.3; }
    {
      computeLB();
      st.init(I,true,&clb);
      construct();
      auto dl=deadline; deadline=start0+chrono::milliseconds((ll)(total0*ph1*1000));
      double a=getenv("P1T0")?atof(getenv("P1T0")):50, b=getenv("P1T1")?atof(getenv("P1T1")):1;
      anneal(a,b,true);
      for (int ext=1; ext<=4 && !st.feasible(); ext++) {
        deadline=start0+chrono::milliseconds((ll)(total0*(ph1+0.1*ext)*1000));
        anneal(a,b,true);
      }
      deadline=dl;
      vector<int> A=st.adm,Rm=st.room,Ot=st.ot;
      ll scost=st.cost;
      st.init(I);
      for(int p=0;p<I.P;p++) if(A[p]>=0) st.insert(p,A[p],Rm[p],Ot[p]);
      fprintf(stderr,"phase1 surrogate %lld real %lld\n",scost,st.cost);
      double c=getenv("P2T0")?atof(getenv("P2T0")):30;
      double p2n=getenv("P2N")?atof(getenv("P2N")):0.5;
      auto now=Clock::now(); double rem=chrono::duration<double>(deadline-now).count();
      deadline=now+chrono::milliseconds((ll)(rem*p2n*1000));
      anneal(c,T1,false,true); fprintf(stderr,"after nurse-only %lld\n",st.cost);
      deadline=dl;
      double e=getenv("P3T0")?atof(getenv("P3T0")):3;
      anneal(e,T1,false);
    }
  }
  void anneal(double T0, double T1, bool surOnly, bool nurseOnly=false) {
    saveBest();
    auto start=Clock::now(); double total=chrono::duration<double>(deadline-start).count();
    double temp=T0; ll it=0;
    while (true) {
      if ((it&255)==0) {
        auto now=Clock::now(); if (now>=deadline) break;
        double frac=chrono::duration<double>(now-start).count()/total;
        temp = T0*pow(T1/T0, frac);
      }
      it++;
      ll c0=st.cost; st.begin(); bool ok;
      int m=surOnly? rnd(40) : nurseOnly? 40+rnd(60) : (urand()<PX? rnd(40) : rnd(100));
      if (m<25) ok=movePatient(); else if (m<32) ok=swapPatients(); else if (m<40) ok=ejectMove(); else if (m<70) ok=nurseChange(); else if (m<85) ok=nurseSwap(); else ok=nurseTailSwap();
      if (!ok) { st.rollback(); continue; }
      ll dc=st.cost-c0;
      if (dc<=0 || urand()<exp(-dc/temp)) { st.commit(); if (!st.sur && st.cost<best.cost) saveBest(); }
      else st.rollback();
    }
    iters=it;
  }
  ll iters=0; int tid=0; double PX=getenv("PX")?atof(getenv("PX")):0.4;
};

int main(int argc,char** argv){
  if (argc<5){ fprintf(stderr,"usage: %s inst sol time seed\n",argv[0]); return 1; }
  auto t0=Clock::now();
  Instance I; I.load(argv[1]);
  double tl=atof(argv[3]); uint64_t seed=atoll(argv[4]);
  double margin = min(3.0, tl*0.05) + 0.5;
  auto deadline=t0+chrono::milliseconds((ll)((tl-margin)*1000));
  int NT=getenv("NT")?atoi(getenv("NT")):4;
  vector<Solver*> solvers; for(int i=0;i<NT;i++) solvers.push_back(new Solver(I, seed*1000003ULL+i*7919ULL+1, deadline));
  vector<thread> th; for(int i=0;i<NT;i++) th.emplace_back([&,i]{ { double a=getenv("T0")?atof(getenv("T0")):20, b=getenv("T1")?atof(getenv("T1")):0.5; solvers[i]->tid=i; solvers[i]->run(a,b);} });
  for (auto& x:th) x.join();
  int bi=0; for(int i=1;i<NT;i++) if (solvers[i]->best.cost<solvers[bi]->best.cost) bi=i;
  for(int i=0;i<NT;i++) fprintf(stderr,"thread %d best %lld iters %lld final %lld check %lld\n",i,solvers[i]->best.cost,solvers[i]->iters,solvers[i]->st.cost,solvers[i]->st.fullCost());
  if (solvers[bi]->best.cost==LLONG_MAX) { // no feasible; write current anyway
    auto& s=solvers[bi]->st; Sol b; b.adm=s.adm; b.room=s.room; b.ot=s.ot; b.rsNurse=s.rsNurse; writeSol(I,b,argv[2]);
  } else writeSol(I, solvers[bi]->best, argv[2]);
  fprintf(stderr,"best %lld\n", solvers[bi]->best.cost);
}
