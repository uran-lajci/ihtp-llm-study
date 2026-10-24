#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
using Clock = chrono::steady_clock;

// ---------------- Instance ----------------
struct Pat {
    string id; bool mand=false, fixed=false; int gender=0, age=0, los=0, rel=0, last=0, dur=0, surgeon=-1;
    int fixedRoom=-1; vector<int> wl, sk; vector<char> incompat; vector<int> okRooms;
};
int D, S, NR, NT, NS, NN, NP, NPat, NOcc, NAge;
int W1,W2,W3,W4,W5,W6,W7,W8;
vector<Pat> pats; vector<int> cap; vector<vector<int>> otAvail, sgMax;
vector<int> nSkill; vector<vector<int>> nMax; // nMax[n][s] -1 if not working
vector<vector<int>> working; // working[s] nurses
vector<string> roomId, otId, nurseId, shiftNames;
long long HW = 2000; int ADAPT=2;

void readInstance(const string& fn) {
    ifstream f(fn); json j; f >> j;
    D = j["days"]; shiftNames.clear(); for (auto& s : j["shift_types"]) shiftNames.push_back(s);
    S = D * 3;
    map<string,int> ageIdx; NAge = 0; for (auto& a : j["age_groups"]) ageIdx[a] = NAge++;
    auto& w = j["weights"]; W1=w["room_mixed_age"]; W2=w["room_nurse_skill"]; W3=w["continuity_of_care"]; W4=w["nurse_eccessive_workload"];
    W5=w["open_operating_theater"]; W6=w["surgeon_transfer"]; W7=w["patient_delay"]; W8=w["unscheduled_optional"];
    map<string,int> rIdx, tIdx, sIdx;
    NR = j["rooms"].size(); for (int r=0;r<NR;r++){ roomId.push_back(j["rooms"][r]["id"]); cap.push_back(j["rooms"][r]["capacity"]); rIdx[roomId[r]]=r; }
    NT = j["operating_theaters"].size(); for (int t=0;t<NT;t++){ otId.push_back(j["operating_theaters"][t]["id"]); otAvail.push_back(j["operating_theaters"][t]["availability"].get<vector<int>>()); }
    NS = j["surgeons"].size(); for (int s=0;s<NS;s++){ sIdx[j["surgeons"][s]["id"]]=s; sgMax.push_back(j["surgeons"][s]["max_surgery_time"].get<vector<int>>()); }
    NN = j["nurses"].size(); nMax.assign(NN, vector<int>(S,-1)); working.assign(S,{});
    map<string,int> shIdx; for (int k=0;k<3;k++) shIdx[shiftNames[k]]=k;
    for (int n=0;n<NN;n++){ auto& jn=j["nurses"][n]; nurseId.push_back(jn["id"]); nSkill.push_back(jn["skill_level"]);
        for (auto& ws: jn["working_shifts"]) { int s=(int)ws["day"]*3+shIdx[ws["shift"]]; nMax[n][s]=ws["max_load"]; working[s].push_back(n);} }
    NPat = j["patients"].size(); NOcc = j["occupants"].size(); NP = NPat+NOcc;
    for (auto& jp : j["patients"]) {
        Pat p; p.id=jp["id"]; p.mand=jp["mandatory"]; p.gender = (jp["gender"]=="A")?0:1; p.age=ageIdx[jp["age_group"]];
        p.los=jp["length_of_stay"]; p.rel=jp["surgery_release_day"]; p.last = p.mand ? (int)jp["surgery_due_day"] : D-1;
        p.dur=jp["surgery_duration"]; p.surgeon=sIdx[jp["surgeon_id"]]; p.incompat.assign(NR,0);
        for (auto& r: jp["incompatible_room_ids"]) p.incompat[rIdx[r]]=1;
        for (int r=0;r<NR;r++) if(!p.incompat[r]) p.okRooms.push_back(r);
        p.wl=jp["workload_produced"].get<vector<int>>(); p.sk=jp["skill_level_required"].get<vector<int>>();
        pats.push_back(p);
    }
    for (auto& jp : j["occupants"]) {
        Pat p; p.id=jp["id"]; p.fixed=true; p.mand=true; p.gender=(jp["gender"]=="A")?0:1; p.age=ageIdx[jp["age_group"]];
        p.los=jp["length_of_stay"]; p.rel=0; p.last=0; p.dur=0; p.fixedRoom=rIdx[jp["room_id"]];
        p.wl=jp["workload_produced"].get<vector<int>>(); p.sk=jp["skill_level_required"].get<vector<int>>();
        p.okRooms={p.fixedRoom}; p.incompat.assign(NR,0);
        pats.push_back(p);
    }
}

// ---------------- State ----------------
struct State {
    vector<int> adm, room, ot;
    vector<int> cnt, gA, gB, ageC; // [r*D+d], ageC[(r*D+d)*NAge+g]
    vector<vector<int>> rdList;
    vector<int> rsLoad, rsNurse; // [r*S+s]
    vector<int> nLoad; // [n*S+s]
    vector<int> pn; vector<int> pDist; // pn[p*NN+n]
    vector<int> sgTime, otTime, sdt, sdDist; // sgTime[sg*D+d], otTime[t*D+d], sdt[(sg*D+d)*NT+t]
    long long soft=0, hard=0;
    mt19937_64 rng;
    long long hw=HW; int adapt=1; long long cost() const { return soft + hw*hard; }
    int rnd(int n){ return (int)(rng()%n); }
    double rnd01(){ return (rng()>>11)*(1.0/9007199254740992.0); }

    void init(uint64_t seed) {
        rng.seed(seed);
        adm.assign(NP,-1); room.assign(NP,-1); ot.assign(NP,-1);
        cnt.assign(NR*D,0); gA=cnt; gB=cnt; ageC.assign(NR*D*NAge,0); rdList.assign(NR*D,{});
        rsLoad.assign(NR*S,0); rsNurse.assign(NR*S,-1); nLoad.assign(NN*S,0);
        pn.assign(NP*NN,0); pDist.assign(NP,0);
        sgTime.assign(NS*D,0); otTime.assign(NT*D,0); sdt.assign(NS*D*NT,0); sdDist.assign(NS*D,0);
        soft=0; hard=0;
        for (int p=0;p<NPat;p++) if(!pats[p].mand) soft += W8;
        for (int r=0;r<NR;r++) for (int s=0;s<S;s++) if(!working[s].empty()) rsNurse[r*S+s]=working[s][rnd(working[s].size())];
    }
    inline long long rdSoft(int idx) const {
        if (cnt[idx]==0) return 0;
        int mn=-1,mx=-1; const int* a=&ageC[idx*NAge];
        for (int g=0;g<NAge;g++) if(a[g]){ if(mn<0) mn=g; mx=g; }
        return (long long)W1*(mx-mn);
    }
    inline long long rdHard(int idx, int r) const { return min(gA[idx],gB[idx]) + max(0, cnt[idx]-cap[r]); }
    inline long long nExc(int n, int s) const { return max(0, nLoad[n*S+s]-nMax[n][s]); }

    void add(int p, int d, int r, int t) {
        const Pat& P = pats[p];
        adm[p]=d; room[p]=r; ot[p]=t;
        if (!P.fixed) {
            if (!P.mand) soft -= W8;
            soft += (long long)W7*(d-P.rel);
            int sg=P.surgeon; int& st=sgTime[sg*D+d];
            hard -= max(0, st-sgMax[sg][d]); st += P.dur; hard += max(0, st-sgMax[sg][d]);
            int& ot_=otTime[t*D+d];
            hard -= max(0, ot_-otAvail[t][d]); if (ot_==0) soft += W5; ot_ += P.dur; hard += max(0, ot_-otAvail[t][d]);
            int& c=sdt[(sg*D+d)*NT+t]; if (c==0){ int& ds=sdDist[sg*D+d]; if(ds>=1) soft+=W6; ds++; } c++;
        }
        int end=min(D,d+P.los);
        for (int dd=d; dd<end; dd++) {
            int idx=r*D+dd;
            soft -= rdSoft(idx); hard -= rdHard(idx,r);
            cnt[idx]++; if(P.gender==0) gA[idx]++; else gB[idx]++; ageC[idx*NAge+P.age]++;
            soft += rdSoft(idx); hard += rdHard(idx,r);
            rdList[idx].push_back(p);
            for (int k=0;k<3;k++) {
                int s=dd*3+k, rel=s-3*d; int w=P.wl[rel], sk=P.sk[rel];
                rsLoad[r*S+s]+=w; int n=rsNurse[r*S+s]; if(n<0) continue;
                soft -= W4*nExc(n,s); nLoad[n*S+s]+=w; soft += W4*nExc(n,s);
                if (sk>nSkill[n]) soft += (long long)W2*(sk-nSkill[n]);
                if (pn[p*NN+n]++==0) { pDist[p]++; soft+=W3; }
            }
        }
    }
    void remove(int p) {
        const Pat& P = pats[p]; int d=adm[p], r=room[p], t=ot[p];
        if (!P.fixed) {
            if (!P.mand) soft += W8;
            soft -= (long long)W7*(d-P.rel);
            int sg=P.surgeon; int& st=sgTime[sg*D+d];
            hard -= max(0, st-sgMax[sg][d]); st -= P.dur; hard += max(0, st-sgMax[sg][d]);
            int& ot_=otTime[t*D+d];
            hard -= max(0, ot_-otAvail[t][d]); ot_ -= P.dur; if (ot_==0) soft -= W5; hard += max(0, ot_-otAvail[t][d]);
            int& c=sdt[(sg*D+d)*NT+t]; c--; if (c==0){ int& ds=sdDist[sg*D+d]; ds--; if(ds>=1) soft-=W6; }
        }
        int end=min(D,d+P.los);
        for (int dd=d; dd<end; dd++) {
            int idx=r*D+dd;
            soft -= rdSoft(idx); hard -= rdHard(idx,r);
            cnt[idx]--; if(P.gender==0) gA[idx]--; else gB[idx]--; ageC[idx*NAge+P.age]--;
            soft += rdSoft(idx); hard += rdHard(idx,r);
            auto& L=rdList[idx]; for (size_t i=0;i<L.size();i++) if(L[i]==p){ L[i]=L.back(); L.pop_back(); break; }
            for (int k=0;k<3;k++) {
                int s=dd*3+k, rel=s-3*d; int w=P.wl[rel], sk=P.sk[rel];
                rsLoad[r*S+s]-=w; int n=rsNurse[r*S+s]; if(n<0) continue;
                soft -= W4*nExc(n,s); nLoad[n*S+s]-=w; soft += W4*nExc(n,s);
                if (sk>nSkill[n]) soft -= (long long)W2*(sk-nSkill[n]);
                if (--pn[p*NN+n]==0) { pDist[p]--; soft-=W3; }
            }
        }
        adm[p]=-1; room[p]=-1; ot[p]=-1;
    }
    void setNurse(int r, int s, int n2) {
        int n1=rsNurse[r*S+s]; if (n1==n2) return;
        int d=s/3; int L=rsLoad[r*S+s];
        soft -= W4*(nExc(n1,s)+nExc(n2,s)); nLoad[n1*S+s]-=L; nLoad[n2*S+s]+=L; soft += W4*(nExc(n1,s)+nExc(n2,s));
        for (int p : rdList[r*D+d]) {
            int rel=s-3*adm[p]; int sk=pats[p].sk[rel];
            soft += (long long)W2*(max(0,sk-nSkill[n2]) - max(0,sk-nSkill[n1]));
            if (--pn[p*NN+n1]==0) { pDist[p]--; soft-=W3; }
            if (pn[p*NN+n2]++==0) { pDist[p]++; soft+=W3; }
        }
        rsNurse[r*S+s]=n2;
    }
};

struct Sol { vector<int> adm, room, ot, rsNurse; long long soft=LLONG_MAX, hard=LLONG_MAX; };

double elapsed(Clock::time_point t0){ return chrono::duration<double>(Clock::now()-t0).count(); }

void greedyInit(State& st) {
    for (int p=NPat;p<NP;p++) st.add(p,0,pats[p].fixedRoom,-1);
    vector<int> order; for (int p=0;p<NPat;p++) order.push_back(p);
    shuffle(order.begin(), order.end(), st.rng);
    stable_sort(order.begin(), order.end(), [&](int a,int b){ if(pats[a].mand!=pats[b].mand) return pats[a].mand; return pats[a].last-pats[a].rel < pats[b].last-pats[b].rel; });
    for (int p : order) {
        const Pat& P=pats[p]; if (P.last<P.rel || P.okRooms.empty()) continue;
        long long best=LLONG_MAX; int bd=-1,br=-1,bt=-1;
        long long base=st.cost();
        int tries=0;
        vector<array<int,3>> opts;
        for (int d=P.rel; d<=P.last; d++) for (int r:P.okRooms) for (int t=0;t<NT;t++) opts.push_back({d,r,t});
        shuffle(opts.begin(),opts.end(),st.rng);
        for (auto& o: opts) { if (++tries>300) break;
            st.add(p,o[0],o[1],o[2]); long long c=st.cost()-base; st.remove(p);
            if (c<best){best=c;bd=o[0];br=o[1];bt=o[2];}
        }
        if (bd>=0 && (P.mand || best<0)) st.add(p,bd,br,bt);
    }
}

void runSA(State& st, Sol& best, double tlimit, Clock::time_point t0, double T0) {
    vector<int> movable; for (int p=0;p<NPat;p++) if(pats[p].last>=pats[p].rel && !pats[p].okRooms.empty()) movable.push_back(p);
    auto save=[&](){ best.adm=st.adm; best.room=st.room; best.ot=st.ot; best.rsNurse=st.rsNurse; best.soft=st.soft; best.hard=st.hard; };
    if (st.hard < best.hard || (st.hard==best.hard && st.soft<best.soft)) save();
    vector<int> optAll; vector<vector<int>> bySurg(NS);
    for (int p: movable) { if(!pats[p].mand) { optAll.push_back(p); bySurg[pats[p].surgeon].push_back(p); } }
    vector<int>& optUns = optAll;
    double T1=getenv("T1")?atof(getenv("T1")):0.5; double start=elapsed(t0); double dur=max(0.01, tlimit-start);
    double T=T0; long long it=0;
    vector<pair<int,int>> nurseUndo;
    auto pickN=[&](int r,int s)->int{
        if (st.rnd(2)) { for (int tr=0;tr<4;tr++){ int k=1+st.rnd(4); int x = st.rnd(2)? s+3*k : s-3*k; if (st.rnd(3)==0) x = s + (st.rnd(2)?1:-1)*(1+st.rnd(2));
                int rr = st.rnd(4)==0 ? st.rnd(NR) : r;
                if (x<0||x>=S) continue; int n=st.rsNurse[rr*S+x]; if (n>=0 && nMax[n][s]>=0) return n; } }
        return working[s][st.rnd(working[s].size())]; };
    while (true) {
        if ((it&255)==0) { double e=elapsed(t0); if (e>=tlimit) break; double fr=(e-start)/dur; T=T0*pow(T1/T0,fr); }
        it++;
        if (st.adapt && (it%20000)==0) { if (st.hard>0) st.hw=min<long long>(5000, st.hw*12/10+1); else st.hw=max<long long>(10, st.hw*10/12); }
        long long before=st.cost();
        int mv=st.rnd(100);
        if (mv<45 && !movable.empty()) {
            int p=movable[st.rnd(movable.size())]; const Pat& P=pats[p];
            int od=st.adm[p], orr=st.room[p], ot=st.ot[p];
            if (od<0) { // schedule
                int d=P.rel+st.rnd(P.last-P.rel+1), r=P.okRooms[st.rnd(P.okRooms.size())], t=st.rnd(NT);
                st.add(p,d,r,t);
                long long dl=st.cost()-before;
                if (dl<=0 || st.rnd01()<exp(-dl/T)) {} else st.remove(p);
            } else {
                int kind=st.rnd(10); int d=od,r=orr,t=ot;
                if (kind<2) { d=P.rel+st.rnd(P.last-P.rel+1); }
                else if (kind<3) { d=od+(st.rnd(2)?1:-1); if (d<P.rel||d>P.last) continue; }
                else if (kind<6) { r=P.okRooms[st.rnd(P.okRooms.size())]; }
                else if (kind<8) { t=st.rnd(NT); }
                else if (kind<9) { d=P.rel+st.rnd(P.last-P.rel+1); r=P.okRooms[st.rnd(P.okRooms.size())]; t=st.rnd(NT); }
                else { if (P.mand) continue; st.remove(p); long long dl=st.cost()-before;
                    if (!(dl<=0 || st.rnd01()<exp(-dl/T))) st.add(p,od,orr,ot); goto chk; }
                if (d==od&&r==orr&&t==ot) continue;
                st.remove(p); st.add(p,d,r,t);
                long long dl=st.cost()-before;
                if (!(dl<=0 || st.rnd01()<exp(-dl/T))) { st.remove(p); st.add(p,od,orr,ot); }
            }
        } else if (mv<52 && !optUns.empty()) { // swap scheduled <-> unscheduled optional of same surgeon
            int q=optAll[st.rnd(optAll.size())]; if (st.adm[q]>=0) continue;
            const Pat& Q=pats[q]; auto& lst=bySurg[Q.surgeon]; if(lst.empty()) continue; int p=lst[st.rnd(lst.size())];
            if (p==q || st.adm[p]<0) continue;
            int pd=st.adm[p],pr=st.room[p],pt=st.ot[p];
            int d = (pd>=Q.rel && pd<=Q.last && st.rnd(4)) ? pd : Q.rel+st.rnd(Q.last-Q.rel+1);
            int r = (!Q.incompat[pr] && st.rnd(2)) ? pr : Q.okRooms[st.rnd(Q.okRooms.size())];
            int t = st.rnd(3) ? pt : st.rnd(NT);
            st.remove(p); st.add(q,d,r,t);
            long long dl=st.cost()-before;
            if (!(dl<=0 || st.rnd01()<exp(-dl/T))) { st.remove(q); st.add(p,pd,pr,pt); }
        } else if (mv<56 && !optUns.empty()) { // remove one optional p, add two unscheduled of same surgeon
            int p=optAll[st.rnd(optAll.size())]; if (st.adm[p]<0) continue;
            auto& lst=bySurg[pats[p].surgeon];
            int q1=lst[st.rnd(lst.size())], q2=lst[st.rnd(lst.size())];
            if (q1==q2 || st.adm[q1]>=0 || st.adm[q2]>=0) continue;
            int pd=st.adm[p],pr=st.room[p],pt=st.ot[p];
            auto pick=[&](int q,int& d,int& r,int& t){ const Pat& Q=pats[q];
                d = (pd>=Q.rel && pd<=Q.last && st.rnd(4)) ? pd : Q.rel+st.rnd(Q.last-Q.rel+1);
                r = (!Q.incompat[pr] && st.rnd(2)) ? pr : Q.okRooms[st.rnd(Q.okRooms.size())];
                t = st.rnd(3) ? pt : st.rnd(NT); };
            int d1,r1,t1,d2,r2,t2; pick(q1,d1,r1,t1); pick(q2,d2,r2,t2);
            st.remove(p); st.add(q1,d1,r1,t1); st.add(q2,d2,r2,t2);
            long long dl=st.cost()-before;
            if (!(dl<=0 || st.rnd01()<exp(-dl/T))) { st.remove(q2); st.remove(q1); st.add(p,pd,pr,pt); }
        } else if (mv<62 && movable.size()>1) { // swap two patients' rooms or days
            int p=movable[st.rnd(movable.size())], q=movable[st.rnd(movable.size())];
            if (p==q || st.adm[p]<0 || st.adm[q]<0) continue;
            int pd=st.adm[p],pr=st.room[p],pt=st.ot[p], qd=st.adm[q],qr=st.room[q],qt=st.ot[q];
            if (st.rnd(2)) { if (pr==qr || pats[p].incompat[qr] || pats[q].incompat[pr]) continue;
                st.remove(p); st.remove(q); st.add(p,pd,qr,pt); st.add(q,qd,pr,qt); }
            else { if (pt==qt && pd==qd) continue; if (qd<pats[p].rel||qd>pats[p].last||pd<pats[q].rel||pd>pats[q].last) continue;
                st.remove(p); st.remove(q); st.add(p,qd,pr,qt); st.add(q,pd,qr,pt); }
            long long dl=st.cost()-before;
            if (!(dl<=0 || st.rnd01()<exp(-dl/T))) { st.remove(p); st.remove(q); st.add(p,pd,pr,pt); st.add(q,qd,qr,qt); }
        } else if (mv<70) { // swap nurses between two rooms over a block of shifts
            int r1=st.rnd(NR), r2=st.rnd(NR), s=st.rnd(S); if (r1==r2) continue;
            int len=st.rnd(3)? 0 : st.rnd(6); int s1=min(S-1,s+len);
            nurseUndo.clear();
            for (int x=s;x<=s1;x++){ int a=st.rsNurse[r1*S+x], b=st.rsNurse[r2*S+x]; if(a==b) continue;
                nurseUndo.push_back({x,a}); st.setNurse(r1,x,b); st.setNurse(r2,x,a); }
            if (nurseUndo.empty()) continue;
            long long dl=st.cost()-before;
            if (!(dl<=0 || st.rnd01()<exp(-dl/T))) for (int i=(int)nurseUndo.size()-1;i>=0;i--){ int x=nurseUndo[i].first; int a=nurseUndo[i].second; int b=st.rsNurse[r1*S+x]; st.setNurse(r1,x,a); st.setNurse(r2,x,b);} 
        } else if (mv<85) { // single nurse change
            int r=st.rnd(NR), s=st.rnd(S); if (st.rdList[r*D+s/3].empty() || working[s].size()<2) continue;
            int n1=st.rsNurse[r*S+s]; int n2=pickN(r,s); if(n1==n2) continue;
            st.setNurse(r,s,n2);
            long long dl=st.cost()-before;
            if (!(dl<=0 || st.rnd01()<exp(-dl/T))) st.setNurse(r,s,n1);
        } else { // nurse block
            int r=st.rnd(NR), s=st.rnd(S); if (st.rdList[r*D+s/3].empty() || working[s].size()<2) continue;
            int n2=pickN(r,s);
            int step = st.rnd(2)?3:1;
            int len=1+st.rnd(step==3?7:9); int s0=s-step*st.rnd(len); while(s0<0) s0+=step; int s1=min(S-1,s0+step*len);
            nurseUndo.clear();
            for (int x=s0;x<=s1;x+=step) if (nMax[n2][x]>=0 && st.rsNurse[r*S+x]!=n2) { nurseUndo.push_back({x,st.rsNurse[r*S+x]}); st.setNurse(r,x,n2); }
            if (nurseUndo.empty()) continue;
            long long dl=st.cost()-before;
            if (!(dl<=0 || st.rnd01()<exp(-dl/T))) for (int i=(int)nurseUndo.size()-1;i>=0;i--) st.setNurse(r,nurseUndo[i].first,nurseUndo[i].second);
        }
        chk:
        if (st.hard < best.hard || (st.hard==best.hard && st.soft<best.soft)) save();
    }
    
}

void writeSol(const Sol& b, const string& fn) {
    json out; out["patients"]=json::array();
    for (int p=0;p<NPat;p++) { json jp; jp["id"]=pats[p].id;
        if (b.adm[p]<0) jp["admission_day"]="none"; else { jp["admission_day"]=b.adm[p]; jp["room"]=roomId[b.room[p]]; jp["operating_theater"]=otId[b.ot[p]]; }
        out["patients"].push_back(jp); }
    vector<int> occ(NR*D,0);
    for (int p=0;p<NP;p++) if (b.adm[p]>=0) for (int d=b.adm[p]; d<min(D,b.adm[p]+pats[p].los); d++) occ[b.room[p]*D+d]++;
    out["nurses"]=json::array();
    for (int n=0;n<NN;n++) { json jn; jn["id"]=nurseId[n]; jn["assignments"]=json::array();
        for (int s=0;s<S;s++) if (nMax[n][s]>=0) { json a; a["day"]=s/3; a["shift"]=shiftNames[s%3]; a["rooms"]=json::array();
            for (int r=0;r<NR;r++) if (b.rsNurse[r*S+s]==n && occ[r*D+s/3]>0) a["rooms"].push_back(roomId[r]);
            jn["assignments"].push_back(a); }
        out["nurses"].push_back(jn); }
    ofstream f(fn); f << out.dump(1) << endl;
}

int main(int argc, char** argv) {
    auto t0=Clock::now();
    if (argc<5) { cerr<<"usage: ihtp inst sol time seed\n"; return 1; }
    string inst=argv[1], solf=argv[2]; double tl=atof(argv[3]); uint64_t seed=strtoull(argv[4],0,10);
    readInstance(inst); if(getenv("W8")) W8=atoi(getenv("W8")); if(getenv("ADAPT")) ADAPT=atoi(getenv("ADAPT"));
    double tlimit = max(0.5, tl - max(1.0, 0.03*tl));
    int nth=4;
    vector<Sol> bests(nth);
    double T0=getenv("T0")?atof(getenv("T0")):200, TR=getenv("TR")?atof(getenv("TR")):20;
    int ncyc=getenv("NCYC")?atoi(getenv("NCYC")):3;
    double tstart=elapsed(t0);
    for (int c=0;c<ncyc;c++) {
        double F0=getenv("F0")?atof(getenv("F0")):0.85; double frac = ncyc==1?1.0:(F0 + (1-F0)*c/(ncyc-1)); double cend = tstart + (tlimit-tstart)*frac;
        Sol gb; if (c>0) { int bi=0; for (int i=1;i<nth;i++) if (bests[i].hard<bests[bi].hard || (bests[i].hard==bests[bi].hard && bests[i].soft<bests[bi].soft)) bi=i; gb=bests[bi]; }
        vector<thread> th;
        for (int i=0;i<nth;i++) th.emplace_back([&,i,c](){
            State st; st.init(seed*1000003ULL + i*7919ULL + 1 + c*104729ULL); st.adapt = (ADAPT==2) ? (i%2==0) : ADAPT;
            if (c==0) {
                double L = getenv("RL")?atof(getenv("RL")):max(15.0, NPat*(D/14.0)*0.4);
                int run=0;
                while (true) {
                    double now=elapsed(t0); if (now>=cend-0.05) break;
                    double e = (cend-now < 1.6*L) ? cend : now+L;
                    if (run>0) { st.init(seed*1000003ULL + i*7919ULL + 77 + run*15485863ULL); st.adapt = (ADAPT==2) ? (i%2==0) : ADAPT; }
                    greedyInit(st);
                    runSA(st, bests[i], e, t0, T0); run++;
                }
                return;
            }
            else { st.rsNurse=gb.rsNurse; for (int p=NPat;p<NP;p++) st.add(p,0,pats[p].fixedRoom,-1);
                   for (int p=0;p<NPat;p++) if (gb.adm[p]>=0) st.add(p,gb.adm[p],gb.room[p],gb.ot[p]); }
            runSA(st, bests[i], cend, t0, c==0?T0:TR);
        });
        for (auto& t: th) t.join();
        cerr << "cycle " << c << " t=" << elapsed(t0) << ":"; for (auto& b: bests) cerr << " " << b.soft << "/" << b.hard; cerr << endl;
    }
    int bi=0; for (int i=1;i<nth;i++) if (bests[i].hard<bests[bi].hard || (bests[i].hard==bests[bi].hard && bests[i].soft<bests[bi].soft)) bi=i;
    cerr << "final soft " << bests[bi].soft << " hard " << bests[bi].hard << endl;
    writeSol(bests[bi], solf);
    return 0;
}
