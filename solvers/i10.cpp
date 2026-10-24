#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

// ---------------- Instance ----------------
struct Person { bool mand=false, occ=false; int gender=0, age=0, los=0, rel=0, last=0, dur=0, surg=-1, fixedRoom=-1; vector<char> incompat; vector<int> wl, sk; string id; };
int D,S,NS,L,G,P,O,NP,R,T,SG,N;
int wAge,wSkill,wCont,wExc,wOpen,wTrans,wDelay,wUns;
vector<Person> pers; vector<int> cap; vector<vector<int>> otAvail, sgMax; vector<int> nSkill; vector<vector<int>> nMax; vector<vector<int>> workN;
vector<string> roomId, otId, nurseId, shiftName;
vector<vector<int>> compatRooms;
ll HWm = 10, HWc=500; const ll HW=1; ll MANDPEN = 500000;

void readInstance(const string& fn){
  ifstream f(fn); json j; f>>j;
  D=j["days"]; L=j["skill_levels"]; S=j["shift_types"].size(); NS=D*S;
  for(auto&x:j["shift_types"]) shiftName.push_back(x);
  vector<string> ages; for(auto&x:j["age_groups"]) ages.push_back(x); G=ages.size();
  auto W=j["weights"]; wAge=W["room_mixed_age"]; wSkill=W["room_nurse_skill"]; wCont=W["continuity_of_care"]; wExc=W["nurse_eccessive_workload"]; wOpen=W["open_operating_theater"]; wTrans=W["surgeon_transfer"]; wDelay=W["patient_delay"]; wUns=W["unscheduled_optional"];
  map<string,int> rI,tI,sI;
  R=j["rooms"].size(); for(int r=0;r<R;r++){ roomId.push_back(j["rooms"][r]["id"]); cap.push_back(j["rooms"][r]["capacity"]); rI[roomId[r]]=r; }
  T=j["operating_theaters"].size(); for(int t=0;t<T;t++){ otId.push_back(j["operating_theaters"][t]["id"]); otAvail.push_back(j["operating_theaters"][t]["availability"].get<vector<int>>()); }
  SG=j["surgeons"].size(); for(int s=0;s<SG;s++){ sI[j["surgeons"][s]["id"]]=s; sgMax.push_back(j["surgeons"][s]["max_surgery_time"].get<vector<int>>()); }
  auto ageIdx=[&](const string&a){ for(int g=0;g<G;g++) if(ages[g]==a) return g; return 0; };
  P=j["patients"].size(); O=j["occupants"].size(); NP=P+O;
  for(auto&jp:j["patients"]){ Person p; p.id=jp["id"]; p.mand=jp["mandatory"]; p.gender=(jp["gender"]=="A"?0:1); p.age=ageIdx(jp["age_group"]); p.los=jp["length_of_stay"]; p.rel=jp["surgery_release_day"]; p.last=p.mand?(int)jp["surgery_due_day"]:D-1; p.dur=jp["surgery_duration"]; p.surg=sI[jp["surgeon_id"]]; p.incompat.assign(R,0); for(auto&x:jp["incompatible_room_ids"]) p.incompat[rI[x]]=1; p.wl=jp["workload_produced"].get<vector<int>>(); p.sk=jp["skill_level_required"].get<vector<int>>(); pers.push_back(p);}
  for(auto&jp:j["occupants"]){ Person p; p.id=jp["id"]; p.occ=true; p.gender=(jp["gender"]=="A"?0:1); p.age=ageIdx(jp["age_group"]); p.los=jp["length_of_stay"]; p.fixedRoom=rI[jp["room_id"]]; p.incompat.assign(R,0); p.wl=jp["workload_produced"].get<vector<int>>(); p.sk=jp["skill_level_required"].get<vector<int>>(); pers.push_back(p);}
  N=j["nurses"].size(); nMax.assign(N,vector<int>(NS,-1)); workN.assign(NS,{});
  for(int n=0;n<N;n++){ auto&jn=j["nurses"][n]; nurseId.push_back(jn["id"]); nSkill.push_back(jn["skill_level"]);
    for(auto&w:jn["working_shifts"]){ int sh=0; for(int k=0;k<S;k++) if(shiftName[k]==w["shift"].get<string>()) sh=k; int s=(int)w["day"]*S+sh; nMax[n][s]=w["max_load"]; workN[s].push_back(n);} }
  if(getenv("NONURSE")){ wSkill=0; wCont=0; wExc=0; }
  compatRooms.assign(P,{}); for(int i=0;i<P;i++) for(int r=0;r<R;r++) if(!pers[i].incompat[r]) compatRooms[i].push_back(r);
}

struct Rng{ uint64_t s; Rng(uint64_t x){s=x*0x9E3779B97F4A7C15ULL+12345;} uint64_t next(){ s^=s<<13; s^=s>>7; s^=s<<17; return s;} int operator()(int n){ return (int)(next()%(uint64_t)n);} double d(){ return (next()>>11)*(1.0/9007199254740992.0);} };

// ---------------- State ----------------
struct State {
  vector<int> adm, room, ot;
  vector<int> rdCnt, rdG, rdAge; vector<vector<int>> rdList;
  vector<int> rsLoad, rsSk, rsn, nLoad;
  vector<int> pnCnt, pDist;
  vector<int> otLoad, otCnt, sgLoad, sgOt;
  ll soft=0, hard=0; int wS=0,wC=0,wE=0;
  ll obj() const { return soft+HW*hard; }
  inline int rd(int r,int d)const{return r*D+d;}
  inline int rs(int r,int s)const{return r*NS+s;}
  void init(Rng& rng){
    adm.assign(NP,-1); room.assign(NP,-1); ot.assign(NP,-1);
    rdCnt.assign(R*D,0); rdG.assign(R*D*2,0); rdAge.assign(R*D*G,0); rdList.assign(R*D,{});
    rsLoad.assign(R*NS,0); rsSk.assign(R*NS*L,0); rsn.assign(R*NS,-1); nLoad.assign(N*NS,0);
    pnCnt.assign(NP*N,0); pDist.assign(NP,0);
    otLoad.assign(T*D,0); otCnt.assign(T*D,0); sgLoad.assign(SG*D,0); sgOt.assign(SG*D*T,0);
    soft=0; hard=0; wS=wSkill; wC=wCont; wE=wExc;
    for(int r=0;r<R;r++) for(int s=0;s<NS;s++) if(!workN[s].empty()) rsn[rs(r,s)]=workN[s][rng(workN[s].size())];
    for(int i=0;i<P;i++) if(pers[i].mand) hard+=MANDPEN; else soft+=wUns;
    for(int i=P;i<NP;i++) add(i,0,pers[i].fixedRoom,-1);
  }
  inline void rdCost(int r,int d,ll&so,ll&ha)const{
    int k=rd(r,d); int c=rdCnt[k]; if(c>cap[r]) ha+=(c-cap[r])*HWc;
    ha+=min(rdG[k*2],rdG[k*2+1])*HWc;
    if(c>1){ int mn=-1,mx=-1; for(int g=0;g<G;g++) if(rdAge[k*G+g]){ if(mn<0)mn=g; mx=g;} so+=(ll)(mx-mn)*wAge; }
  }
  inline void skCost(int r,int s,ll&so,ll&ha)const{
    int k=rs(r,s); int n=rsn[k];
    if(n<0){ if(rdCnt[rd(r,s/S)]>0) ha+=HWc; return; }
    int ns=nSkill[n]; ll c=0; for(int l=ns+1;l<L;l++) c+=(ll)rsSk[k*L+l]*(l-ns); so+=c*wS;
  }
  inline void nCost(int n,int s,ll&so)const{ if(n<0)return; int e=nLoad[n*NS+s]-nMax[n][s]; if(e>0) so+=(ll)e*wE; }
  inline void otCost(int t,int d,ll&so,ll&ha)const{ int k=t*D+d; if(otCnt[k]>0) so+=wOpen; int e=otLoad[k]-otAvail[t][d]; if(e>0) ha+=e*HWm; }
  inline void sgCost(int g,int d,ll&so,ll&ha)const{ int k=g*D+d; int e=sgLoad[k]-sgMax[g][d]; if(e>0) ha+=e*HWm; int c=0; for(int t=0;t<T;t++) if(sgOt[k*T+t]) c++; if(c>1) so+=(ll)(c-1)*wTrans; }
  void upd(int i,int d,int r,int t,int sign){
    const Person& p=pers[i]; ll so=0,ha=0;
    int dend=min(D,d+p.los);
    for(int dd=d;dd<dend;dd++){
      int k=rd(r,dd);
      ll b1=0,b2=0; rdCost(r,dd,b1,b2);
      rdCnt[k]+=sign; rdG[k*2+p.gender]+=sign; rdAge[k*G+p.age]+=sign;
      if(sign>0) rdList[k].push_back(i); else { auto&v=rdList[k]; for(size_t q=0;q<v.size();q++) if(v[q]==i){ v[q]=v.back(); v.pop_back(); break; } }
      rdCost(r,dd,so,ha); so-=b1; ha-=b2;
      soft+=so; hard+=ha; so=0; ha=0;
      for(int sh=0;sh<S;sh++){
        int s=dd*S+sh; int kk=s-d*S; int kr=rs(r,s); int n=rsn[kr];
        ll a=0,b=0,c=0;
        skCost(r,s,a,b); nCost(n,s,a); 
        rsLoad[kr]+=sign*p.wl[kk]; rsSk[kr*L+p.sk[kk]]+=sign; if(n>=0) nLoad[n*NS+s]+=sign*p.wl[kk];
        ll a2=0,b2=0; skCost(r,s,a2,b2); nCost(n,s,a2);
        soft+=a2-a; hard+=b2-b; (void)c;
        if(n>=0){ int& pc=pnCnt[i*N+n]; if(sign>0){ if(pc++==0){pDist[i]++; soft+=wC;} } else { if(--pc==0){pDist[i]--; soft-=wC;} } }
      }
    }
    if(t>=0){
      int g=p.surg; ll a=0,b=0; otCost(t,d,a,b); sgCost(g,d,a,b);
      otLoad[t*D+d]+=sign*p.dur; otCnt[t*D+d]+=sign; sgLoad[g*D+d]+=sign*p.dur; sgOt[(g*D+d)*T+t]+=sign;
      ll a2=0,b2=0; otCost(t,d,a2,b2); sgCost(g,d,a2,b2); soft+=a2-a; hard+=b2-b;
    }
    if(!p.occ){
      if(sign>0){ soft+=(ll)(d-p.rel)*wDelay; if(p.mand) hard-=MANDPEN; else soft-=wUns; }
      else { soft-=(ll)(d-p.rel)*wDelay; if(p.mand) hard+=MANDPEN; else soft+=wUns; }
    }
  }
  void add(int i,int d,int r,int t){ adm[i]=d; room[i]=r; ot[i]=t; upd(i,d,r,t,+1); }
  void rem(int i){ upd(i,adm[i],room[i],ot[i],-1); adm[i]=-1; room[i]=-1; ot[i]=-1; }
  void setNurse(int r,int s,int n){
    int kr=rs(r,s); int old=rsn[kr]; if(old==n) return;
    ll a=0,b=0; skCost(r,s,a,b); nCost(old,s,a); nCost(n,s,a);
    if(old>=0) nLoad[old*NS+s]-=rsLoad[kr]; nLoad[n*NS+s]+=rsLoad[kr]; rsn[kr]=n;
    ll a2=0,b2=0; skCost(r,s,a2,b2); nCost(old,s,a2); nCost(n,s,a2); soft+=a2-a; hard+=b2-b;
    for(int i:rdList[rd(r,s/S)]){
      if(old>=0){ if(--pnCnt[i*N+old]==0){pDist[i]--; soft-=wC;} }
      if(pnCnt[i*N+n]++==0){pDist[i]++; soft+=wC;}
    }
  }
  void rebuild(){
    vector<int> a0=adm,r0=room,t0=ot;
    adm.assign(NP,-1); room.assign(NP,-1); ot.assign(NP,-1);
    rdCnt.assign(R*D,0); rdG.assign(R*D*2,0); rdAge.assign(R*D*G,0); rdList.assign(R*D,{});
    rsLoad.assign(R*NS,0); rsSk.assign(R*NS*L,0); nLoad.assign(N*NS,0); pnCnt.assign(NP*N,0); pDist.assign(NP,0);
    otLoad.assign(T*D,0); otCnt.assign(T*D,0); sgLoad.assign(SG*D,0); sgOt.assign(SG*D*T,0);
    soft=0; hard=0; for(int i=0;i<P;i++) if(pers[i].mand) hard+=MANDPEN; else soft+=wUns;
    for(int i=0;i<NP;i++) if(a0[i]>=0) add(i,a0[i],r0[i],t0[i]);
  }
  ll fullCheck(ll& h){ // recompute from scratch for debugging
    State t2; Rng rr(1); t2.init(rr); t2.rsn=rsn; // need consistent nurses
    // rebuild: reinit with nurses
    t2.adm.assign(NP,-1); t2.room.assign(NP,-1); t2.ot.assign(NP,-1);
    t2.rdCnt.assign(R*D,0); t2.rdG.assign(R*D*2,0); t2.rdAge.assign(R*D*G,0); t2.rdList.assign(R*D,{});
    t2.rsLoad.assign(R*NS,0); t2.rsSk.assign(R*NS*L,0); t2.nLoad.assign(N*NS,0); t2.pnCnt.assign(NP*N,0); t2.pDist.assign(NP,0);
    t2.otLoad.assign(T*D,0); t2.otCnt.assign(T*D,0); t2.sgLoad.assign(SG*D,0); t2.sgOt.assign(SG*D*T,0);
    t2.soft=0; t2.hard=0; for(int i=0;i<P;i++) if(pers[i].mand) t2.hard+=MANDPEN; else t2.soft+=wUns;
    for(int i=0;i<NP;i++) if(adm[i]>=0) t2.add(i,adm[i],room[i],ot[i]);
    h=t2.hard; return t2.soft;
  }
};

// ---------------- Output ----------------
void writeSol(const State& st,const string& fn){
  json j; j["patients"]=json::array();
  for(int i=0;i<P;i++){ json p; p["id"]=pers[i].id; if(st.adm[i]<0) p["admission_day"]="none"; else { p["admission_day"]=st.adm[i]; p["room"]=roomId[st.room[i]]; p["operating_theater"]=otId[st.ot[i]]; } j["patients"].push_back(p); }
  j["nurses"]=json::array();
  for(int n=0;n<N;n++){ json jn; jn["id"]=nurseId[n]; jn["assignments"]=json::array();
    for(int s=0;s<NS;s++) if(nMax[n][s]>=0){ json a; a["day"]=s/S; a["shift"]=shiftName[s%S]; a["rooms"]=json::array();
      for(int r=0;r<R;r++) if(st.rsn[r*NS+s]==n) a["rooms"].push_back(roomId[r]); jn["assignments"].push_back(a);} j["nurses"].push_back(jn);}
  ofstream f(fn); f<<j.dump(1)<<endl;
}

// ---------------- Search ----------------
using Clock=chrono::steady_clock;
Clock::time_point t0; double tlim;
double elapsed(){ return chrono::duration<double>(Clock::now()-t0).count(); }

struct Result{ State best; ll bestObj=LLONG_MAX; bool feas=false; long iters=0; };

void runSA(int tid, uint64_t seed, double endTime, Result& res, const State* start, double T0r){
  Rng rng(seed); State st; if(start) st=*start; else st.init(rng);
  double T0=getenv("T0")?atof(getenv("T0")):200, T1=getenv("T1")?atof(getenv("T1")):0.5;
  if(start) T0=T0r;
  double ph1=getenv("PH1")?atof(getenv("PH1")):0.0; double T0b=getenv("T0B")?atof(getenv("T0B")):50;
  double startT=elapsed(); double switchT=startT+ph1*(endTime-startT); bool phase1=ph1>0 && !start;
  if(phase1){ st.wS=st.wC=st.wE=0; st.rebuild(); }
  ll cur=st.obj(); long it=0; double temp=T0; double segStart=startT, segEnd=phase1?switchT:endTime;
  auto accept=[&](ll delta)->bool{ if(delta<=0) return true; return rng.d()<exp(-(double)delta/temp); };
  auto record=[&](){ if(st.hard==0 && st.soft<res.bestObj){ res.bestObj=st.soft; res.best=st; res.feas=true; } };
  vector<int> cand; cand.reserve(64);
  auto pickDay=[&](int i)->int{ const Person&p=pers[i];
    if(rng(2)){ cand.clear(); for(int d=p.rel;d<=p.last;d++) if(st.sgLoad[p.surg*D+d]+p.dur<=sgMax[p.surg][d]) cand.push_back(d); if(!cand.empty()) return cand[rng(cand.size())]; }
    return p.rel+rng(p.last-p.rel+1); };
  auto pickOT=[&](int i,int d)->int{ const Person&p=pers[i]; int g=p.surg;
    if(rng(10)<8){ cand.clear(); for(int t=0;t<T;t++) if(st.sgOt[(g*D+d)*T+t]>0 && st.otLoad[t*D+d]+p.dur<=otAvail[t][d]) cand.push_back(t); if(!cand.empty()) return cand[rng(cand.size())];
      for(int t=0;t<T;t++) if(st.otCnt[t*D+d]>0 && st.otLoad[t*D+d]+p.dur<=otAvail[t][d]) cand.push_back(t); if(!cand.empty()) return cand[rng(cand.size())]; }
    return rng(T); };
  auto pickRoom=[&](int i,int d)->int{ const Person&p=pers[i]; auto&cr=compatRooms[i]; int r=cr[rng(cr.size())];
    for(int q=0;q<4;q++){ int k=r*D+d; if(st.rdCnt[k]<cap[r] && st.rdG[k*2+(1-p.gender)]==0) return r; r=cr[rng(cr.size())]; } return r; };
  while(true){
    if((it&1023)==0){ double e=elapsed(); if(e>=endTime) break;
      if(phase1 && e>=switchT){ phase1=false; st.wS=wSkill; st.wC=wCont; st.wE=wExc; st.rebuild(); cur=st.obj(); segStart=e; segEnd=endTime; T0=T0b; }
      double f=(e-segStart)/(segEnd-segStart); temp=T0*pow(T1/T0,f); }
    it++;
    int mv=rng(100);
    if(mv<45){ // patient move
      int i=rng(P); const Person&p=pers[i];
      if(st.adm[i]<0){
        int d=pickDay(i); int r=pickRoom(i,d); int t=pickOT(i,d);
        ll before=cur; st.add(i,d,r,t); ll a=st.obj(); if(accept(a-before)) cur=a; else st.rem(i);
      } else {
        int od=st.adm[i],orr=st.room[i],ot=st.ot[i];
        int k=rng(10);
        if(k==0 && !p.mand){ st.rem(i); ll a=st.obj(); if(accept(a-cur)) cur=a; else st.add(i,od,orr,ot); }
        else {
          int d=od,r=orr,t=ot;
          if(k<=2) d=p.rel+rng(p.last-p.rel+1);
          else if(k==3){ d=pickDay(i); t=pickOT(i,d); }
          else if(k<=5) r=compatRooms[i][rng(compatRooms[i].size())];
          else if(k<=7) t=rng(T);
          else if(k==8){ d=max(p.rel,min(p.last,od+(rng(2)?1:-1))); }
          else { d=pickDay(i); r=pickRoom(i,d); t=pickOT(i,d);}
          if(d==od&&r==orr&&t==ot) continue;
          st.rem(i); st.add(i,d,r,t); ll a=st.obj(); if(accept(a-cur)) cur=a; else { st.rem(i); st.add(i,od,orr,ot);} 
        }
      }
    } else if(mv<52){ // replace scheduled i with unscheduled j
      int j=rng(P); if(st.adm[j]>=0) continue; int i=rng(P); if(st.adm[i]<0||i==j) continue;
      const Person&pj=pers[j]; if(pers[i].mand && !pj.mand) continue;
      int di=st.adm[i],ri=st.room[i],ti=st.ot[i];
      int d=di; if(d<pj.rel||d>pj.last||rng(4)==0) d=pj.rel+rng(pj.last-pj.rel+1);
      int r=ri; if(pj.incompat[r]) r=compatRooms[j][rng(compatRooms[j].size())];
      int tj=ti; if(d!=di||rng(2)) tj=pickOT(j,d);
      st.rem(i); st.add(j,d,r,tj); ll a=st.obj(); if(accept(a-cur)) cur=a; else { st.rem(j); st.add(i,di,ri,ti);} 
    } else if(mv<58){ // swap two patients
      int i=rng(P), j=rng(P); if(i==j||st.adm[i]<0||st.adm[j]<0) continue;
      const Person&pi=pers[i]; const Person&pj=pers[j];
      int di=st.adm[i],ri=st.room[i],ti=st.ot[i],dj=st.adm[j],rj=st.room[j],tj=st.ot[j];
      int ndi,nri,nti,ndj,nrj,ntj;
      if(rng(2)){ ndi=di;nti=ti;nri=rj; ndj=dj;ntj=tj;nrj=ri; }
      else { ndi=dj;nri=rj;nti=tj; ndj=di;nrj=ri;ntj=ti; if(pi.surg==pj.surg){ } }
      if(ndi<pi.rel||ndi>pi.last||ndj<pj.rel||ndj>pj.last||pi.incompat[nri]||pj.incompat[nrj]) continue;
      if(ndi==di&&nri==ri&&nti==ti) continue;
      st.rem(i); st.rem(j); st.add(i,ndi,nri,nti); st.add(j,ndj,nrj,ntj);
      ll a=st.obj(); if(accept(a-cur)) cur=a; else { st.rem(i); st.rem(j); st.add(i,di,ri,ti); st.add(j,dj,rj,tj);} 
    } else if(mv<75){ // single nurse change
      int r=rng(R), s=rng(NS); for(int q=0;q<5&&st.rdCnt[r*D+s/S]==0;q++){ r=rng(R); s=rng(NS);} auto&w=workN[s]; if(w.size()<2) continue;
      int n=w[rng(w.size())]; int old=st.rsn[r*NS+s]; if(n==old) continue;
      st.setNurse(r,s,n); ll a=st.obj(); if(accept(a-cur)) cur=a; else st.setNurse(r,s,old);
    } else if(mv<88){ // block nurse change: same shift type, consecutive days where n works
      int r=rng(R), s=rng(NS); for(int q=0;q<5&&st.rdCnt[r*D+s/S]==0;q++){ r=rng(R); s=rng(NS);} auto&w=workN[s]; if(w.empty()) continue;
      int n=w[rng(w.size())]; int len=1+rng(7); bool anyType=rng(2);
      vector<pair<int,int>> ch;
      bool skip=rng(2); if(!anyType){ for(int k=0;k<len;k++){ int ss=s+k*S; if(ss>=NS) break; if(nMax[n][ss]<0){ if(skip) continue; else break; } int old=st.rsn[r*NS+ss]; if(old!=n){ ch.push_back({ss,old}); st.setNurse(r,ss,n);} } }
      else { int d0=s/S; for(int k=0;k<len;k++){ int dd=d0+k; if(dd>=D) break; int ss=-1; for(int h=0;h<S;h++) if(nMax[n][dd*S+h]>=0) ss=dd*S+h; if(ss<0) break; if(st.rdCnt[r*D+dd]==0) continue; int old=st.rsn[r*NS+ss]; if(old!=n){ ch.push_back({ss,old}); st.setNurse(r,ss,n);} } }
      // also previous days
      if(ch.empty()) continue;
      ll a=st.obj(); if(accept(a-cur)) cur=a; else for(int q=ch.size()-1;q>=0;q--) st.setNurse(r,ch[q].first,ch[q].second);
    } else { // swap nurses between two rooms in same shift (possibly block)
      int r1=rng(R), r2=rng(R); if(r1==r2) continue; int s=rng(NS); int len=1+rng(4);
      vector<int> done;
      for(int k=0;k<len;k++){ int ss=s+k*S; if(ss>=NS) break; int n1=st.rsn[r1*NS+ss], n2=st.rsn[r2*NS+ss]; if(n1==n2||n1<0||n2<0) continue; st.setNurse(r1,ss,n2); st.setNurse(r2,ss,n1); done.push_back(ss);} 
      if(done.empty()) continue;
      ll a=st.obj(); if(accept(a-cur)) cur=a; else for(int q=done.size()-1;q>=0;q--){ int ss=done[q]; int n1=st.rsn[r1*NS+ss], n2=st.rsn[r2*NS+ss]; st.setNurse(r1,ss,n2); st.setNurse(r2,ss,n1);} 
    }
    if(!phase1 && st.hard==0 && st.soft<res.bestObj) record();
  }
  res.iters=it;
}

int main(int argc,char**argv){
  t0=Clock::now();
  if(argc<5){ cerr<<"usage: ihtp inst sol time seed\n"; return 1; }
  string inst=argv[1], out=argv[2]; tlim=atof(argv[3]); uint64_t seed=atoll(argv[4]);
  readInstance(inst);
  if(getenv("HWM")) HWm=atoll(getenv("HWM")); if(getenv("HWC")) HWc=atoll(getenv("HWC"));
  double endTime=tlim-max(1.0,0.02*tlim);
  int nth=4; vector<Result> res(nth);
  double r1=getenv("R1")?atof(getenv("R1")):0.6; int NR=getenv("NR")?atoi(getenv("NR")):0; double T0r=getenv("T0R")?atof(getenv("T0R")):30;
  double st0=elapsed();
  for(int round=0;round<=NR;round++){
    double e0=elapsed(); double eEnd = round==0 ? st0+r1*(endTime-st0) : e0+(endTime-e0)/(NR-round+1);
    if(NR==0) eEnd=endTime;
    int bi=-1; for(int k=0;k<nth;k++) if(res[k].feas&&(bi<0||res[k].bestObj<res[bi].bestObj)) bi=k;
    State startS; const State* sp=nullptr; if(bi>=0){ startS=res[bi].best; sp=&startS; }
    vector<thread> th;
    for(int k=0;k<nth;k++) th.emplace_back(runSA,k,seed*1000+k+1+round*77,eEnd,ref(res[k]),sp,T0r);
    for(auto&t:th) t.join();
    if(getenv("VERB")){ cerr<<"round "<<round<<" t="<<elapsed()<<":"; for(int k=0;k<nth;k++) cerr<<" "<<(res[k].feas?res[k].bestObj:-1); cerr<<"\n"; }
  }
  int bi=-1; for(int k=0;k<nth;k++){ cerr<<"thread "<<k<<" iters "<<res[k].iters<<" best "<<(res[k].feas?res[k].bestObj:-1)<<"\n"; if(res[k].feas&&(bi<0||res[k].bestObj<res[bi].bestObj)) bi=k; }
  if(bi<0){ cerr<<"no feasible\n"; State st; Rng r(1); st.init(r); writeSol(st,out); return 0; }
  ll h; ll s=res[bi].best.fullCheck(h); cerr<<"best "<<res[bi].bestObj<<" recheck soft "<<s<<" hard "<<h<<"\n";
  writeSol(res[bi].best,out);
}
