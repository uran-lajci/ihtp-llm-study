#include <bits/stdc++.h>
#include "json.hpp"
using json = nlohmann::json;
using namespace std;
using Clock = chrono::steady_clock;

struct Person { int gender=0, age=0, los=0, release=0, last=0, dur=0, surgeon=-1; bool mand=false; vector<int> wl, sk; vector<char> incompat; string id; int fixedRoom=-1; };
int D,S,NS,G,P,O,NP,R,T,NSu,NN;
int wAge,wSkill,wCont,wWork,wOpen,wTrans,wDelay,wUnsch;
vector<Person> per; vector<int> cap; vector<vector<int>> otAvail, surMax; vector<int> nSkill; vector<vector<int>> nMax;
vector<vector<int>> avail; vector<vector<int>> compatRooms, surPat;
vector<string> shiftNames, roomIds, otIds, nurseIds;
const long long HW1=2000, HW2=30;
thread_local double hmul=1.0; double PN=0.45, PP=0.40, PU=0.08; double HMIN=0.1, HMAX=3.0;
Clock::time_point tStart; double timeLimit;
double elapsed(){ return chrono::duration<double>(Clock::now()-tStart).count(); }

void readInstance(const string& fn){
  ifstream f(fn); json j; f>>j;
  D=j["days"]; for(auto&s:j["shift_types"]) shiftNames.push_back(s); S=shiftNames.size(); NS=D*S;
  vector<string> ages; for(auto&a:j["age_groups"]) ages.push_back(a); G=ages.size();
  auto& w=j["weights"]; wAge=w["room_mixed_age"]; wSkill=w["room_nurse_skill"]; wCont=w["continuity_of_care"]; wWork=w["nurse_eccessive_workload"]; wOpen=w["open_operating_theater"]; wTrans=w["surgeon_transfer"]; wDelay=w["patient_delay"]; wUnsch=w["unscheduled_optional"];
  map<string,int> roomIdx, surIdx, ageIdx, shIdx;
  for(int i=0;i<G;i++) ageIdx[ages[i]]=i; for(int i=0;i<S;i++) shIdx[shiftNames[i]]=i;
  for(auto& r: j["rooms"]){ roomIdx[r["id"]]=roomIds.size(); roomIds.push_back(r["id"]); cap.push_back(r["capacity"]); } R=roomIds.size();
  for(auto& s: j["surgeons"]){ surIdx[s["id"]]=surMax.size(); surMax.push_back(s["max_surgery_time"].get<vector<int>>()); } NSu=surMax.size();
  for(auto& t: j["operating_theaters"]){ otIds.push_back(t["id"]); otAvail.push_back(t["availability"].get<vector<int>>()); } T=otIds.size();
  P=j["patients"].size(); O=j["occupants"].size(); NP=P+O; per.resize(NP);
  for(int i=0;i<P;i++){ auto& p=j["patients"][i]; Person& q=per[i]; q.id=p["id"]; q.mand=p["mandatory"]; q.gender=(p["gender"]=="A")?0:1; q.age=ageIdx[p["age_group"]]; q.los=p["length_of_stay"]; q.release=p["surgery_release_day"]; q.last = q.mand? (int)p["surgery_due_day"] : D-1; q.dur=p["surgery_duration"]; q.surgeon=surIdx[p["surgeon_id"]]; q.wl=p["workload_produced"].get<vector<int>>(); q.sk=p["skill_level_required"].get<vector<int>>(); q.incompat.assign(R,0); if(p.contains("incompatible_room_ids")&&!p["incompatible_room_ids"].is_null()) for(auto& r:p["incompatible_room_ids"]) q.incompat[roomIdx[r]]=1; }
  for(int i=0;i<O;i++){ auto& p=j["occupants"][i]; Person& q=per[P+i]; q.id=p["id"]; q.mand=true; q.gender=(p["gender"]=="A")?0:1; q.age=ageIdx[p["age_group"]]; q.los=p["length_of_stay"]; q.wl=p["workload_produced"].get<vector<int>>(); q.sk=p["skill_level_required"].get<vector<int>>(); q.fixedRoom=roomIdx[p["room_id"]]; q.incompat.assign(R,0); }
  NN=j["nurses"].size(); nMax.assign(NN, vector<int>(NS,-1)); avail.assign(NS,{});
  for(int n=0;n<NN;n++){ auto& x=j["nurses"][n]; nurseIds.push_back(x["id"]); nSkill.push_back(x["skill_level"]); for(auto& ws:x["working_shifts"]){ int gs=(int)ws["day"]*S+shIdx[ws["shift"]]; nMax[n][gs]=ws["max_load"]; avail[gs].push_back(n);} }
  surPat.assign(NSu,{}); for(int i=0;i<P;i++) surPat[per[i].surgeon].push_back(i);
  compatRooms.assign(P,{}); for(int i=0;i<P;i++) for(int r=0;r<R;r++) if(!per[i].incompat[r]) compatRooms[i].push_back(r);
}

struct Sol { vector<int> adm, room, ot; vector<int> rsN; long long cost; };

struct State {
  vector<int> adm, room, ot;
  vector<int> rdCnt, rdA, rdB, rdAge; vector<vector<int>> rdList; // r*D+d
  vector<int> otLoad, otCnt, surLoad, surOt; // t*D+d ; s*D+d ; (s*D+d)*T+t
  vector<int> rsN; // r*NS+gs
  vector<int> nsLoad; // n*NS+gs
  vector<int> pn; vector<int> dist; // i*NN+n
  long long soft=0, hcnt=0, hmin=0;
  long long total() const { return soft + (long long)(hmul*(HW1*hcnt + HW2*hmin)); }
  long long trueCost() const { return soft + HW1*hcnt + HW2*hmin; }
  void init(mt19937& rng, const vector<int>* nurses=nullptr){
    adm.assign(NP,-1); room.assign(NP,-1); ot.assign(NP,-1);
    rdCnt.assign(R*D,0); rdA=rdCnt; rdB=rdCnt; rdAge.assign(R*D*G,0); rdList.assign(R*D,{});
    otLoad.assign(T*D,0); otCnt=otLoad; surLoad.assign(NSu*D,0); surOt.assign(NSu*D*T,0);
    rsN.assign(R*NS,-1); nsLoad.assign(NN*NS,0); pn.assign(NP*NN,0); dist.assign(NP,0);
    soft=hcnt=hmin=0;
    if(nurses) rsN=*nurses; else
    for(int r=0;r<R;r++) for(int gs=0;gs<NS;gs++) if(!avail[gs].empty()) rsN[r*NS+gs]=avail[gs][rng()%avail[gs].size()];
    for(int i=0;i<P;i++){ if(per[i].mand) hcnt++; else soft+=wUnsch; }
    for(int i=P;i<NP;i++) toggle(i,0,per[i].fixedRoom,-1,+1);
  }
  inline void rdEval(int k, int r, long long& h, long long& s){
    int c=rdCnt[k]; h=max(0,c-cap[r])+min(rdA[k],rdB[k]); s=0;
    if(c>1){ int mn=-1,mx=-1; const int* a=&rdAge[k*G]; for(int g=0;g<G;g++) if(a[g]){ if(mn<0) mn=g; mx=g; } s=(long long)wAge*(mx-mn); }
  }
  inline long long wlc(int n,int gs,int load){ return max(0, load-nMax[n][gs]); }
  void toggle(int p, int d, int r, int t, int sg){
    Person& q=per[p];
    int e=min(D,d+q.los);
    for(int dd=d; dd<e; dd++){
      int k=r*D+dd; long long h0,s0,h1,s1; rdEval(k,r,h0,s0);
      rdCnt[k]+=sg; if(q.gender==0) rdA[k]+=sg; else rdB[k]+=sg; rdAge[k*G+q.age]+=sg;
      if(sg>0) rdList[k].push_back(p); else { auto& L=rdList[k]; for(size_t x=0;x<L.size();x++) if(L[x]==p){ L[x]=L.back(); L.pop_back(); break; } }
      rdEval(k,r,h1,s1); hcnt+=h1-h0; soft+=s1-s0;
      for(int kk=0;kk<S;kk++){
        int gs=dd*S+kk, rel=gs-d*S, n=rsN[r*NS+gs]; if(n<0) continue;
        int& L=nsLoad[n*NS+gs]; long long b=wlc(n,gs,L); L+=sg*q.wl[rel]; soft+=wWork*(wlc(n,gs,L)-b);
        soft+=sg*wSkill*max(0,q.sk[rel]-nSkill[n]);
        int& c=pn[p*NN+n]; if(sg>0){ if(c==0){dist[p]++; soft+=wCont;} c++; } else { c--; if(c==0){dist[p]--; soft-=wCont;} }
      }
    }
    if(p>=P) return;
    {int k=t*D+d; long long b=max(0,otLoad[k]-otAvail[t][d]); int oc=otCnt[k]>0; otLoad[k]+=sg*q.dur; otCnt[k]+=sg; hmin+=max(0,otLoad[k]-otAvail[t][d])-b; soft+=wOpen*((otCnt[k]>0)-oc);}
    {int u=q.surgeon, k=u*D+d; long long b=max(0,surLoad[k]-surMax[u][d]); surLoad[k]+=sg*q.dur; hmin+=max(0,surLoad[k]-surMax[u][d])-b;
     int& c=surOt[k*T+t]; if(sg>0){ if(c==0){ int cntOther=0; for(int x=0;x<T;x++) if(surOt[k*T+x]) cntOther++; if(cntOther>0) soft+=wTrans; } c++; }
     else { c--; if(c==0){ int cntOther=0; for(int x=0;x<T;x++) if(surOt[k*T+x]) cntOther++; if(cntOther>0) soft-=wTrans; } } }
    soft+=sg*wDelay*(d-q.release);
    if(q.mand) hcnt-=sg; else soft-=sg*wUnsch;
    if(sg>0){ adm[p]=d; room[p]=r; ot[p]=t; } else { adm[p]=-1; room[p]=-1; ot[p]=-1; }
  }
  void add(int p,int d,int r,int t){ toggle(p,d,r,t,+1); }
  void rem(int p){ toggle(p,adm[p],room[p],ot[p],-1); }
  void setNurse(int r, int gs, int n1){
    int n0=rsN[r*NS+gs]; if(n0==n1) return; int d=gs/S; auto& L=rdList[r*D+d];
    int load=0; long long sk=0;
    for(int i: L){ int rel=gs-(i<P?adm[i]:0)*S; load+=per[i].wl[rel]; int req=per[i].sk[rel]; sk+=max(0,req-nSkill[n1])-max(0,req-nSkill[n0]);
      int& c0=pn[i*NN+n0]; c0--; if(c0==0){dist[i]--; soft-=wCont;} int& c1=pn[i*NN+n1]; if(c1==0){dist[i]++; soft+=wCont;} c1++; }
    soft+=wSkill*sk;
    if(load){ int& a=nsLoad[n0*NS+gs]; long long b=wlc(n0,gs,a); a-=load; soft+=wWork*(wlc(n0,gs,a)-b);
      int& c=nsLoad[n1*NS+gs]; b=wlc(n1,gs,c); c+=load; soft+=wWork*(wlc(n1,gs,c)-b); }
    rsN[r*NS+gs]=n1;
  }
  Sol snap() const { return Sol{adm,room,ot,rsN,trueCost()}; }
};

void writeSol(const Sol& s, const string& fn){
  json j; j["patients"]=json::array();
  for(int i=0;i<P;i++){ json p; p["id"]=per[i].id; if(s.adm[i]<0) p["admission_day"]="none"; else { p["admission_day"]=s.adm[i]; p["room"]=roomIds[s.room[i]]; p["operating_theater"]=otIds[s.ot[i]]; } j["patients"].push_back(p); }
  j["nurses"]=json::array();
  for(int n=0;n<NN;n++){ json x; x["id"]=nurseIds[n]; x["assignments"]=json::array();
    for(int gs=0;gs<NS;gs++) if(nMax[n][gs]>=0){ json a; a["day"]=gs/S; a["shift"]=shiftNames[gs%S]; a["rooms"]=json::array(); for(int r=0;r<R;r++) if(s.rsN[r*NS+gs]==n) a["rooms"].push_back(roomIds[r]); x["assignments"].push_back(a);} j["nurses"].push_back(x); }
  string tmp=fn+".tmp"; { ofstream f(tmp); f<<j.dump(1); } rename(tmp.c_str(), fn.c_str());
}

mutex gMtx; Sol gBest; bool gHave=false; string outFile; double lastWrite=-100;
void report(const State& st){
  if(st.hcnt||st.hmin) return;
  lock_guard<mutex> lk(gMtx);
  if(!gHave || st.trueCost()<gBest.cost){ gBest=st.snap(); gHave=true; if(elapsed()-lastWrite>5){ writeSol(gBest,outFile); lastWrite=elapsed(); } }
}

void greedyInsert(State& st, mt19937& rng){
  vector<int> order(P); iota(order.begin(),order.end(),0); shuffle(order.begin(),order.end(),rng);
  stable_sort(order.begin(),order.end(),[](int a,int b){ if(per[a].mand!=per[b].mand) return per[a].mand>per[b].mand; return per[a].last-per[a].release < per[b].last-per[b].release; });
  for(int p: order){
    long long base=st.total(), best=LLONG_MAX; int bd=-1,br=-1,bt=-1;
    for(int d=per[p].release; d<=per[p].last; d++) for(int r: compatRooms[p]) for(int t=0;t<T;t++){
      st.add(p,d,r,t); long long c=st.total(); st.rem(p); if(c<best){best=c;bd=d;br=r;bt=t;} }
    if(bd>=0 && best<base) st.add(p,bd,br,bt);
  }
}

void runSA(int tid, unsigned seed){
  mt19937 rng(seed);
  State st; st.init(rng); greedyInsert(st,rng);
  report(st);
  auto U=[&](){ return (rng()>>8)*(1.0/16777216.0); };
  double T0=150, T1=0.3; if(getenv("T0")) T0=atof(getenv("T0")); if(getenv("T1")) T1=atof(getenv("T1")); double endT=timeLimit;
  double tA=elapsed(); double Tcur=T0; long long it=0;
  int nc=max(1,min(8,400/max(1,P))); if(getenv("NC")) nc=atoi(getenv("NC"));
  int units = nc==1?1:nc+1; int cyc=0; double unit=(endT-tA)/units;
  double t0=tA, t1=(nc==1)?endT:tA+unit; double T0c=T0;
  vector<int> sched; vector<pair<int,int>> chg; int syncIdx=0; double syncAt[3]={0.5,0.75,0.9};
  while(true){
    if((it&1023)==0){
      double now=elapsed(); if(now>=endT) break;
      if(now>=t1){
        cyc++; t0=now;
        if(cyc<nc-1){ t1=tA+unit*(cyc+1); st.init(rng); greedyInsert(st,rng); report(st); }
        else { t1=endT; T0c=T0*0.2; Sol b; bool ok=false; { lock_guard<mutex> lk(gMtx); if(gHave){ b=gBest; ok=true; } }
          if(ok){ st.init(rng,&b.rsN); for(int p=0;p<P;p++) if(b.adm[p]>=0) st.add(p,b.adm[p],b.room[p],b.ot[p]); } }
      }
      bool last = (t1>=endT);
      double frc=(now-t0)/(t1-t0);
      if(last && syncIdx<3 && frc>=syncAt[syncIdx]){ syncIdx++; Sol b; bool ok=false; { lock_guard<mutex> lk(gMtx); if(gHave){ b=gBest; ok=true; } }
        if(ok && b.cost<st.trueCost()){ st.init(rng,&b.rsN); for(int p=0;p<P;p++) if(b.adm[p]>=0) st.add(p,b.adm[p],b.room[p],b.ot[p]); } }
      if(st.hcnt||st.hmin) hmul=min(HMAX,hmul*1.02); else hmul=max(HMIN,hmul*0.99);
      Tcur=T0c*pow(T1/T0c,frc); }
    it++;
    long long before=st.total();
    double mv=U();
    if(mv<PN){
      // nurse move
      int r=rng()%R, gs=rng()%NS;
      for(int tries=0; tries<4 && st.rdList[r*D+gs/S].empty(); tries++){ r=rng()%R; gs=rng()%NS; }
      auto& av=avail[gs]; if(av.size()<2) continue;
      int n0=st.rsN[r*NS+gs];
      double km=U();
      int n1=av[rng()%av.size()];
      { auto& L=st.rdList[r*D+gs/S]; if(!L.empty() && U()<0.5){ int i=L[rng()%L.size()]; int a=(i<P?st.adm[i]:0); int e=min(D,a+per[i].los); int g=a*S+rng()%((e-a)*S); int c=st.rsN[r*NS+g]; if(c>=0 && nMax[c][gs]>=0) n1=c; } }
      if(km<0.3){
        if(n1==n0) continue;
        int len=1+rng()%6; chg.clear();
        int g0=gs, g1=min(NS, gs+len*S);
        if(U()<0.5){ g0=max(0, gs-len*S+1); g1=gs+1; }
        for(int g=g0; g<g1; g++) if(nMax[n1][g]>=0){ int o=st.rsN[r*NS+g]; if(o!=n1){ chg.push_back({g,o}); st.setNurse(r,g,n1);} }
        long long dl=st.total()-before;
        if(dl<=0 || U()<exp(-dl/Tcur)){ report(st);} else { for(int x=(int)chg.size()-1;x>=0;x--) st.setNurse(r,chg[x].first,chg[x].second); }
      } else if(km<0.65){
        if(n1==n0) continue;
        st.setNurse(r,gs,n1);
        long long dl=st.total()-before;
        if(dl<=0 || U()<exp(-dl/Tcur)){ report(st);} else st.setNurse(r,gs,n0);
      } else {
        int r2=rng()%R; if(r2==r) continue; int n1=st.rsN[r2*NS+gs]; if(n1==n0) continue;
        st.setNurse(r,gs,n1); st.setNurse(r2,gs,n0);
        long long dl=st.total()-before;
        if(dl<=0 || U()<exp(-dl/Tcur)){ report(st);} else { st.setNurse(r2,gs,n1); st.setNurse(r,gs,n0); }
      }
    } else if(mv<PN+PP){
      int p=rng()%P; Person& q=per[p];
      int od=st.adm[p], orr=st.room[p], ot=st.ot[p];
      int nd,nr,nt; double k=U();
      if(od>=0 && !q.mand && k<0.08){
        st.rem(p); long long dl=st.total()-before;
        if(dl<=0 || U()<exp(-dl/Tcur)) report(st); else st.add(p,od,orr,ot);
        continue;
      }
      if(od<0 || k<0.4){
        nd=q.release+rng()%(q.last-q.release+1); if(U()<0.3){ int w=q.last-q.release+1; nd=q.release+min(w-1,(int)(rng()%min(w,4))); } nr=compatRooms[p][rng()%compatRooms[p].size()]; nt=rng()%T;
        if(U()<0.6){ int u=q.surgeon; for(int x=0;x<T;x++) if(st.surOt[(u*D+nd)*T+x] && !(x==ot && nd==od)) { nt=x; break; } }
      } else if(k<0.65){ nd=od; nt=ot; nr=compatRooms[p][rng()%compatRooms[p].size()]; if(nr==orr) continue; }
      else if(k<0.8){ nd=od; nr=orr; nt=rng()%T; if(nt==ot) continue; }
      else { nd=od+(U()<0.5?-1:1)*(1+rng()%2); nr=orr; nt=ot; if(nd<q.release||nd>q.last) continue; }
      if(od>=0) st.rem(p);
      st.add(p,nd,nr,nt);
      long long dl=st.total()-before;
      if(dl<=0 || U()<exp(-dl/Tcur)) report(st); else { st.rem(p); if(od>=0) st.add(p,od,orr,ot); }
    } else if(mv<PN+PP+PU){
      // swap scheduled p with unscheduled q (or insert q and eject a conflicting patient)
      int q2=rng()%P; if(st.adm[q2]>=0) continue; Person& Q=per[q2];
      int nd=Q.release+rng()%(Q.last-Q.release+1);
      int u=Q.surgeon; int p=-1;
      // pick a patient of same surgeon on day nd, else random scheduled patient
      { int cnt=0; for(int x=0;x<T;x++){ int k=x*D+nd; (void)k; }
        for(int pp=0;pp<P;pp++) if(st.adm[pp]==nd && per[pp].surgeon==u){ cnt++; if(rng()%cnt==0) p=pp; } }
      if(p<0 || U()<0.3){ int pp=rng()%P; if(st.adm[pp]>=0) p=pp; }
      if(p<0 || per[p].mand) continue;
      int dp=st.adm[p], rp=st.room[p], tp=st.ot[p];
      int nr = Q.incompat[rp] ? compatRooms[q2][rng()%compatRooms[q2].size()] : rp;
      if(U()<0.3) nr=compatRooms[q2][rng()%compatRooms[q2].size()];
      int nt = (dp==nd)? tp : rng()%T;
      if(dp!=nd){ for(int x=0;x<T;x++) if(st.surOt[(u*D+nd)*T+x]) { nt=x; break; } }
      st.rem(p); st.add(q2,nd,nr,nt);
      long long dl=st.total()-before;
      if(dl<=0 || U()<exp(-dl/Tcur)) report(st); else { st.rem(q2); st.add(p,dp,rp,tp); }
    } else {
      // swap two scheduled patients
      int p=rng()%P; if(st.adm[p]<0) continue;
      int q2; if(U()<0.5){ auto& L=surPat[per[p].surgeon]; q2=L[rng()%L.size()]; } else q2=rng()%P;
      if(p==q2 || st.adm[q2]<0) continue;
      int dp=st.adm[p], rp=st.room[p], tp=st.ot[p], dq=st.adm[q2], rq=st.room[q2], tq=st.ot[q2];
      int mode=rng()%3; // 0 rooms only, 1 days only, 2 both
      bool swapDay=mode>=1, swapRoom=mode!=1;
      int ndp=dp, ndq=dq, ntp=tp, ntq=tq, nrp=rp, nrq=rq;
      if(swapDay){ if(dp==dq) continue; ndp=dq; ndq=dp; ntp=tq; ntq=tp; if(ndp<per[p].release||ndp>per[p].last||ndq<per[q2].release||ndq>per[q2].last) continue; }
      if(swapRoom){ if(rp==rq) continue; nrp=rq; nrq=rp; if(per[p].incompat[rq]||per[q2].incompat[rp]) continue; }
      st.rem(p); st.rem(q2); st.add(p,ndp,nrp,ntp); st.add(q2,ndq,nrq,ntq);
      long long dl=st.total()-before;
      if(dl<=0 || U()<exp(-dl/Tcur)) report(st); else { st.rem(p); st.rem(q2); st.add(p,dp,rp,tp); st.add(q2,dq,rq,tq); }
    }
  }
  if(tid==0) fprintf(stderr,"iters %lld final %lld (h %lld %lld)\n", it, st.total(), st.hcnt, st.hmin);
}

int main(int argc, char** argv){
  tStart=Clock::now();
  if(argc<5){ fprintf(stderr,"usage: ihtp inst sol time seed\n"); return 1; }
  outFile=argv[2]; double tl=atof(argv[3]); unsigned seed=atoi(argv[4]);
  readInstance(argv[1]);
  if(getenv("PN")) PN=atof(getenv("PN")); if(getenv("PP")) PP=atof(getenv("PP")); if(getenv("PU")) PU=atof(getenv("PU"));
  timeLimit = max(0.5, tl - max(1.0, tl*0.01) - 0.5);
  int nth=4; if(getenv("IHTP_THREADS")) nth=atoi(getenv("IHTP_THREADS")); vector<thread> th;
  for(int i=0;i<nth;i++) th.emplace_back(runSA,i,seed*1000+i*7919+1);
  for(auto& t:th) t.join();
  if(gHave){ writeSol(gBest,outFile); fprintf(stderr,"best %lld time %.1f\n", gBest.cost, elapsed()); }
  else { fprintf(stderr,"no feasible solution found\n"); State st; mt19937 rng(seed); st.init(rng); writeSol(st.snap(),outFile); }
  return 0;
}
