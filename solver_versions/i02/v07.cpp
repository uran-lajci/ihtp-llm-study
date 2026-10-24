// IHTP solver: simulated annealing on hard-feasible space with incremental evaluation.
#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static const ll BIG = 100000;

struct Person {
    bool occ = false;
    int gender = 0, age = 0, los = 0;
    vector<int> wl, sk;
    bool mand = false;
    int rel = 0, last = 0, dur = 0, surg = -1, fixedRoom = -1;
    vector<char> incomp;
    string id;
};

struct Inst {
    int D, S, NS, A, R, T, U, N, P, O, NP; // P patients, O occupants, NP=P+O
    ll w[8];
    vector<int> cap; vector<string> roomId, otId, nurseId, shiftName;
    vector<vector<int>> avail, maxt;
    vector<int> skill; vector<vector<int>> maxl; vector<vector<int>> workN;
    vector<Person> per;
} I;

void readInst(const string& fn) {
    ifstream f(fn); json j; f >> j;
    I.D = j["days"]; I.S = j["shift_types"].size(); I.NS = I.D * I.S;
    for (auto& s : j["shift_types"]) I.shiftName.push_back(s);
    vector<string> ages; for (auto& a : j["age_groups"]) ages.push_back(a);
    I.A = ages.size();
    auto& W = j["weights"];
    I.w[0] = W["room_mixed_age"]; I.w[1] = W["room_nurse_skill"]; I.w[2] = W["continuity_of_care"];
    I.w[3] = W["nurse_eccessive_workload"]; I.w[4] = W["open_operating_theater"]; I.w[5] = W["surgeon_transfer"];
    I.w[6] = W["patient_delay"]; I.w[7] = W["unscheduled_optional"];
    if (getenv("ZN")) { I.w[1] = I.w[2] = I.w[3] = 0; }
    map<string,int> rmap, smap, tmap;
    I.R = j["rooms"].size();
    for (int r = 0; r < I.R; r++) { I.roomId.push_back(j["rooms"][r]["id"]); I.cap.push_back(j["rooms"][r]["capacity"]); rmap[I.roomId[r]] = r; }
    I.T = j["operating_theaters"].size();
    for (int t = 0; t < I.T; t++) { I.otId.push_back(j["operating_theaters"][t]["id"]); I.avail.push_back(j["operating_theaters"][t]["availability"].get<vector<int>>()); }
    I.U = j["surgeons"].size();
    for (int u = 0; u < I.U; u++) { smap[j["surgeons"][u]["id"]] = u; I.maxt.push_back(j["surgeons"][u]["max_surgery_time"].get<vector<int>>()); }
    I.N = j["nurses"].size();
    I.maxl.assign(I.N, vector<int>(I.NS, -1)); I.workN.assign(I.NS, {});
    map<string,int> shmap; for (int s = 0; s < I.S; s++) shmap[I.shiftName[s]] = s;
    for (int n = 0; n < I.N; n++) {
        auto& jn = j["nurses"][n]; I.nurseId.push_back(jn["id"]); I.skill.push_back(jn["skill_level"]);
        for (auto& ws : jn["working_shifts"]) {
            int s = (int)ws["day"] * I.S + shmap[ws["shift"]];
            I.maxl[n][s] = ws["max_load"]; I.workN[s].push_back(n);
        }
    }
    auto ageIdx = [&](const string& a) { for (int i = 0; i < I.A; i++) if (ages[i] == a) return i; return 0; };
    I.P = j["patients"].size(); I.O = j["occupants"].size(); I.NP = I.P + I.O;
    for (auto& jp : j["patients"]) {
        Person p; p.id = jp["id"]; p.gender = jp["gender"] == "A" ? 0 : 1; p.age = ageIdx(jp["age_group"]);
        p.los = jp["length_of_stay"]; p.wl = jp["workload_produced"].get<vector<int>>(); p.sk = jp["skill_level_required"].get<vector<int>>();
        p.mand = jp["mandatory"]; p.rel = jp["surgery_release_day"];
        p.last = p.mand ? (int)jp["surgery_due_day"] : I.D - 1;
        p.dur = jp["surgery_duration"]; p.surg = smap[jp["surgeon_id"]];
        p.incomp.assign(I.R, 0);
        if (jp.contains("incompatible_room_ids") && !jp["incompatible_room_ids"].is_null())
            for (auto& x : jp["incompatible_room_ids"]) p.incomp[rmap[x]] = 1;
        I.per.push_back(p);
    }
    for (auto& jo : j["occupants"]) {
        Person p; p.occ = true; p.id = jo["id"]; p.gender = jo["gender"] == "A" ? 0 : 1; p.age = ageIdx(jo["age_group"]);
        p.los = jo["length_of_stay"]; p.wl = jo["workload_produced"].get<vector<int>>(); p.sk = jo["skill_level_required"].get<vector<int>>();
        p.fixedRoom = rmap[jo["room_id"]]; p.incomp.assign(I.R, 0);
        I.per.push_back(p);
    }
}

struct RNG {
    uint64_t s;
    RNG(uint64_t x) : s(x * 0x9E3779B97F4A7C15ULL + 12345) {}
    uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    int operator()(int n) { return (int)(next() % (uint64_t)n); }
    double real() { return (next() >> 11) * (1.0 / 9007199254740992.0); }
};

struct State {
    vector<int> adm, room, ot;
    vector<int> roomCnt; vector<int> roomGen; vector<int> roomAge; // [r*D+d], [..*2+g], [..*A+a]
    vector<vector<int>> rdList; // r*D+d
    vector<int> nurseOf; // r*NS+s
    vector<int> load; // n*NS+s
    vector<int> pcnt; // i*N+n
    vector<int> otLoad, otCnt; // t*D+d
    vector<int> surgLoad, surgDist; // u*D+d
    vector<int> surgOt; // (u*D+d)*T+t
    ll cost = 0;

    int ageCost(int rd) const {
        int mn = -1, mx = -1;
        for (int a = 0; a < I.A; a++) if (roomAge[rd * I.A + a]) { if (mn < 0) mn = a; mx = a; }
        return mn < 0 ? 0 : mx - mn;
    }
    void init(RNG& rng) {
        int D = I.D;
        adm.assign(I.NP, -1); room.assign(I.NP, -1); ot.assign(I.NP, -1);
        roomCnt.assign(I.R * D, 0); roomGen.assign(I.R * D * 2, 0); roomAge.assign(I.R * D * I.A, 0);
        rdList.assign(I.R * D, {});
        nurseOf.assign(I.R * I.NS, 0);
        for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) nurseOf[r * I.NS + s] = I.workN[s].empty() ? 0 : I.workN[s][rng(I.workN[s].size())];
        load.assign(I.N * I.NS, 0); pcnt.assign(I.NP * I.N, 0);
        otLoad.assign(I.T * D, 0); otCnt.assign(I.T * D, 0);
        surgLoad.assign(I.U * D, 0); surgDist.assign(I.U * D, 0); surgOt.assign(I.U * D * I.T, 0);
        cost = 0;
        for (int i = 0; i < I.P; i++) cost += I.per[i].mand ? BIG : I.w[7];
        for (int i = I.P; i < I.NP; i++) add(i, 0, I.per[i].fixedRoom, -1);
    }
    bool canAdd(int i, int d, int r, int t) const {
        const Person& p = I.per[i];
        if (d < p.rel || d > p.last || p.incomp[r]) return false;
        if (surgLoad[p.surg * I.D + d] + p.dur > I.maxt[p.surg][d]) return false;
        if (otLoad[t * I.D + d] + p.dur > I.avail[t][d]) return false;
        int e = min(I.D, d + p.los);
        for (int dd = d; dd < e; dd++) {
            int rd = r * I.D + dd;
            if (roomCnt[rd] >= I.cap[r] || roomGen[rd * 2 + 1 - p.gender]) return false;
        }
        return true;
    }
    ll add(int i, int d, int r, int t) {
        const Person& p = I.per[i];
        ll delta = 0;
        adm[i] = d; room[i] = r; ot[i] = t;
        int e = min(I.D, d + p.los);
        for (int dd = d; dd < e; dd++) {
            int rd = r * I.D + dd;
            int b = ageCost(rd);
            roomAge[rd * I.A + p.age]++;
            delta += I.w[0] * (ageCost(rd) - b);
            roomCnt[rd]++; roomGen[rd * 2 + p.gender]++; rdList[rd].push_back(i);
            for (int sh = 0; sh < I.S; sh++) {
                int s = dd * I.S + sh, k = s - d * I.S, n = nurseOf[r * I.NS + s];
                delta += I.w[1] * max(0, p.sk[k] - I.skill[n]);
                int& L = load[n * I.NS + s]; int ml = I.maxl[n][s];
                int eb = max(0, L - ml); L += p.wl[k]; delta += I.w[3] * (max(0, L - ml) - eb);
                if (pcnt[i * I.N + n]++ == 0) delta += I.w[2];
            }
        }
        if (!p.occ) {
            int td = t * I.D + d;
            if (otCnt[td]++ == 0) delta += I.w[4];
            otLoad[td] += p.dur;
            int ud = p.surg * I.D + d;
            surgLoad[ud] += p.dur;
            if (surgOt[ud * I.T + t]++ == 0) { if (surgDist[ud]++ >= 1) delta += I.w[5]; }
            delta += I.w[6] * (d - p.rel);
            delta -= p.mand ? BIG : I.w[7];
        }
        cost += delta;
        return delta;
    }
    ll remove(int i) {
        const Person& p = I.per[i];
        ll delta = 0;
        int d = adm[i], r = room[i], t = ot[i];
        int e = min(I.D, d + p.los);
        for (int dd = d; dd < e; dd++) {
            int rd = r * I.D + dd;
            int b = ageCost(rd);
            roomAge[rd * I.A + p.age]--;
            delta += I.w[0] * (ageCost(rd) - b);
            roomCnt[rd]--; roomGen[rd * 2 + p.gender]--;
            auto& v = rdList[rd];
            for (size_t q = 0; q < v.size(); q++) if (v[q] == i) { v[q] = v.back(); v.pop_back(); break; }
            for (int sh = 0; sh < I.S; sh++) {
                int s = dd * I.S + sh, k = s - d * I.S, n = nurseOf[r * I.NS + s];
                delta -= I.w[1] * max(0, p.sk[k] - I.skill[n]);
                int& L = load[n * I.NS + s]; int ml = I.maxl[n][s];
                int eb = max(0, L - ml); L -= p.wl[k]; delta += I.w[3] * (max(0, L - ml) - eb);
                if (--pcnt[i * I.N + n] == 0) delta -= I.w[2];
            }
        }
        if (!p.occ) {
            int td = t * I.D + d;
            if (--otCnt[td] == 0) delta -= I.w[4];
            otLoad[td] -= p.dur;
            int ud = p.surg * I.D + d;
            surgLoad[ud] -= p.dur;
            if (--surgOt[ud * I.T + t] == 0) { if (--surgDist[ud] >= 1) delta -= I.w[5]; }
            delta -= I.w[6] * (d - p.rel);
            delta += p.mand ? BIG : I.w[7];
        }
        adm[i] = -1; room[i] = -1; ot[i] = -1;
        cost += delta;
        return delta;
    }
    ll setNurse(int r, int s, int n2) {
        int& slot = nurseOf[r * I.NS + s];
        int n1 = slot;
        if (n1 == n2) return 0;
        ll delta = 0;
        int d = s / I.S;
        int Ltot = 0;
        for (int i : rdList[r * I.D + d]) {
            const Person& p = I.per[i];
            int k = s - adm[i] * I.S;
            delta += I.w[1] * (max(0, p.sk[k] - I.skill[n2]) - max(0, p.sk[k] - I.skill[n1]));
            Ltot += p.wl[k];
            if (--pcnt[i * I.N + n1] == 0) delta -= I.w[2];
            if (pcnt[i * I.N + n2]++ == 0) delta += I.w[2];
        }
        if (Ltot) {
            int& L1 = load[n1 * I.NS + s]; int m1 = I.maxl[n1][s];
            delta += I.w[3] * (max(0, L1 - Ltot - m1) - max(0, L1 - m1)); L1 -= Ltot;
            int& L2 = load[n2 * I.NS + s]; int m2 = I.maxl[n2][s];
            delta += I.w[3] * (max(0, L2 + Ltot - m2) - max(0, L2 - m2)); L2 += Ltot;
        }
        slot = n2;
        cost += delta;
        return delta;
    }
};

// full cost recompute for verification
ll fullCost(const State& st) {
    ll c = 0;
    int D = I.D;
    for (int r = 0; r < I.R; r++) for (int d = 0; d < D; d++) c += I.w[0] * st.ageCost(r * D + d);
    vector<set<int>> pn(I.NP);
    vector<int> load(I.N * I.NS, 0);
    for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) {
        int n = st.nurseOf[r * I.NS + s];
        for (int i : st.rdList[r * D + s / I.S]) {
            int k = s - st.adm[i] * I.S;
            c += I.w[1] * max(0, I.per[i].sk[k] - I.skill[n]);
            load[n * I.NS + s] += I.per[i].wl[k];
            pn[i].insert(n);
        }
    }
    for (int i = 0; i < I.NP; i++) c += I.w[2] * pn[i].size();
    for (int n = 0; n < I.N; n++) for (int s = 0; s < I.NS; s++) if (I.maxl[n][s] >= 0) c += I.w[3] * max(0, load[n * I.NS + s] - I.maxl[n][s]);
    for (int t = 0; t < I.T; t++) for (int d = 0; d < D; d++) c += I.w[4] * (st.otCnt[t * D + d] > 0);
    for (int u = 0; u < I.U; u++) for (int d = 0; d < D; d++) c += I.w[5] * max(0, st.surgDist[u * D + d] - 1);
    for (int i = 0; i < I.P; i++) {
        if (st.adm[i] >= 0) c += I.w[6] * (st.adm[i] - I.per[i].rel);
        else c += I.per[i].mand ? BIG : I.w[7];
    }
    return c;
}

chrono::steady_clock::time_point T0;
double elapsed() { return chrono::duration<double>(chrono::steady_clock::now() - T0).count(); }

struct Result { ll cost = LLONG_MAX; vector<int> adm, room, ot, nurseOf; };
mutex gmx; Result gbest;
double envd(const char* k, double def) { const char* v = getenv(k); return v ? atof(v) : def; }
void loadState(State& st, const Result& R, RNG& rng) {
    st.init(rng);
    for (int r = 0; r < I.R; r++) for (int s = 0; s < I.NS; s++) st.setNurse(r, s, R.nurseOf[r * I.NS + s]);
    for (int i = 0; i < I.P; i++) if (R.adm[i] >= 0) st.add(i, R.adm[i], R.room[i], R.ot[i]);
}

void runSA(int tid, uint64_t seed, double tEnd, Result& res) {
    RNG rng(seed);
    State st; st.init(rng);
    // greedy initial: insert patients (mandatory first) at random feasible positions
    vector<int> order(I.P); iota(order.begin(), order.end(), 0);
    shuffle(order.begin(), order.end(), std::mt19937(seed));
    stable_sort(order.begin(), order.end(), [](int a, int b) {
        if (I.per[a].mand != I.per[b].mand) return I.per[a].mand > I.per[b].mand;
        return I.per[a].last - I.per[a].rel < I.per[b].last - I.per[b].rel; });
    for (int i : order) {
        const Person& p = I.per[i];
        ll best = LLONG_MAX; int bd = -1, br = -1, bt = -1;
        for (int d = p.rel; d <= p.last; d++) for (int r = 0; r < I.R; r++) for (int t = 0; t < I.T; t++) {
            if (!st.canAdd(i, d, r, t)) continue;
            ll dl = st.add(i, d, r, t); st.remove(i);
            if (dl < best) { best = dl; bd = d; br = r; bt = t; }
        }
        if (bd >= 0 && best < 0) st.add(i, bd, br, bt);
    }
    Result& R = res;
    if (getenv("INIT")) {
        ifstream f(getenv("INIT")); json j; f >> j;
        Result L; L.adm.assign(I.NP, -1); L.room.assign(I.NP, -1); L.ot.assign(I.NP, -1); L.nurseOf = st.nurseOf;
        map<string,int> pm, rm, tm, nm;
        for (int i = 0; i < I.P; i++) pm[I.per[i].id] = i;
        for (int r = 0; r < I.R; r++) rm[I.roomId[r]] = r;
        for (int t = 0; t < I.T; t++) tm[I.otId[t]] = t;
        for (int n = 0; n < I.N; n++) nm[I.nurseId[n]] = n;
        for (auto& jp : j["patients"]) if (jp["admission_day"] != "none") { int i = pm[jp["id"].get<string>()]; L.adm[i] = jp["admission_day"]; L.room[i] = rm[jp["room"].get<string>()]; L.ot[i] = tm[jp["operating_theater"].get<string>()]; }
        for (auto& jn : j["nurses"]) { int n = nm[jn["id"].get<string>()]; for (auto& a : jn["assignments"]) { int s = (int)a["day"] * I.S; for (int k = 0; k < I.S; k++) if (I.shiftName[k] == a["shift"].get<string>()) s += k; for (auto& x : a["rooms"]) L.nurseOf[rm[x.get<string>()]*I.NS+s] = n; } }
        loadState(st, L, rng);
    }
    int pmv = getenv("NURSEONLY") ? 50 : 0;
    int REP = (int)envd("REP", 50);
    int B1 = (int)envd("B1", 40), B2 = B1 + (int)envd("BS", 10);
    int B3 = B2 + (100 - B2) / 2, B4 = B3 + (100 - B3) * 2 / 5;
    auto save = [&]() { R.cost = st.cost; R.adm = st.adm; R.room = st.room; R.ot = st.ot; R.nurseOf = st.nurseOf; };
    save();
    double tStart = elapsed();
    vector<pair<int,int>> undo; // (r*NS+s, oldnurse)
    auto repair = [&](int r, int d, int los) -> ll {
        ll delta = 0;
        int e = min(I.D, d + los);
        for (int s = d * I.S; s < e * I.S; s++) {
            int cur = st.nurseOf[r * I.NS + s], bn = cur; ll bd = 0;
            for (int n : I.workN[s]) { if (n == cur) continue; ll dl = st.setNurse(r, s, n); if (dl < bd) { bd = dl; bn = n; } st.setNurse(r, s, cur); }
            if (bn != cur) { undo.push_back({r * I.NS + s, cur}); delta += st.setNurse(r, s, bn); }
        }
        return delta;
    };
    double Thi = envd("THI", 40.0) * (1 + 0.3 * tid), Tlo = envd("TLO", 0.3);
    int cycles = (int)envd("CYC", max(1.0, (tEnd - tStart) / 12.0));
    int curCycle = 0;
    double T = Thi;
    ll it = 0;
    double dur = max(1e-3, tEnd - tStart);
    while (true) {
        if ((it & 255) == 0) {
            double el = elapsed();
            if (el >= tEnd) break;
            double frac = (el - tStart) / dur;
            int cc = (int)(frac * cycles);
            if (cc != curCycle) {
                curCycle = cc;
                lock_guard<mutex> lk(gmx);
                if (R.cost < gbest.cost) gbest = R;
                if (gbest.cost < R.cost || rng(2)) loadState(st, gbest, rng);
            }
            double cf = fmod(frac * cycles, 1.0);
            T = Thi * pow(Tlo / Thi, cf);
        }
        it++;
        int mv = pmv + rng(100 - pmv);
        ll delta;
        if (mv < B1) {
            // patient move
            int i = rng(I.P);
            const Person& p = I.per[i];
            if (st.adm[i] < 0) {
                int d = p.rel + rng(p.last - p.rel + 1), r = rng(I.R), t = rng(I.T);
                if (!st.canAdd(i, d, r, t)) {
                    if (!p.mand || p.incomp[r]) continue;
                    // ejection: remove optional patients blocking this slot
                    vector<int> vic;
                    int e = min(I.D, d + p.los);
                    bool roomBad = false;
                    for (int dd = d; dd < e; dd++) { int rd = r * I.D + dd; if (st.roomCnt[rd] >= I.cap[r] || st.roomGen[rd * 2 + 1 - p.gender]) roomBad = true; }
                    if (roomBad) for (int dd = d; dd < e; dd++) for (int q : st.rdList[r * I.D + dd]) if (q < I.P && (st.roomCnt[r*I.D+dd] >= I.cap[r] || I.per[q].gender != p.gender)) vic.push_back(q);
                    if (st.otLoad[t * I.D + d] + p.dur > I.avail[t][d] || st.surgLoad[p.surg * I.D + d] + p.dur > I.maxt[p.surg][d])
                        for (int q = 0; q < I.P; q++) if (st.adm[q] == d && (st.ot[q] == t || I.per[q].surg == p.surg)) vic.push_back(q);
                    sort(vic.begin(), vic.end()); vic.erase(unique(vic.begin(), vic.end()), vic.end());
                    if (vic.empty()) continue;
                    for (size_t a = vic.size(); a > 1; a--) swap(vic[a - 1], vic[rng(a)]);
                    stable_sort(vic.begin(), vic.end(), [](int a, int b) { return I.per[a].mand < I.per[b].mand; });
                    vector<array<int,4>> old; ll costBefore = st.cost;
                    for (int q : vic) { old.push_back({q, st.adm[q], st.room[q], st.ot[q]}); st.remove(q); if (st.canAdd(i, d, r, t)) break; }
                    if (st.canAdd(i, d, r, t)) {
                        st.add(i, d, r, t);
                        ll dl = st.cost - costBefore;
                        if (!(dl <= 0 || rng.real() < exp(-dl / T))) {
                            st.remove(i);
                            for (auto& o : old) st.add(o[0], o[1], o[2], o[3]);
                        }
                    }
                    else for (auto& o : old) st.add(o[0], o[1], o[2], o[3]);
                    continue;
                }
                delta = st.add(i, d, r, t);
                if (delta <= 0 || rng.real() < exp(-delta / T)) {} else st.remove(i);
            } else {
                int od = st.adm[i], orr = st.room[i], ot = st.ot[i];
                if (!p.mand && rng(20) == 0) {
                    delta = st.remove(i);
                    if (delta <= 0 || rng.real() < exp(-delta / T)) {} else st.add(i, od, orr, ot);
                    continue;
                }
                int d = od, r = orr, t = ot;
                int k = rng(5);
                if (k == 0) d = p.rel + rng(p.last - p.rel + 1);
                else if (k == 1) r = rng(I.R);
                else if (k == 2) t = rng(I.T);
                else if (k == 3) { d = max(p.rel, min(p.last, od + (rng(2) ? 1 : -1))); }
                else { d = p.rel + rng(p.last - p.rel + 1); r = rng(I.R); t = rng(I.T); }
                if (d == od && r == orr && t == ot) continue;
                delta = st.remove(i);
                if (!st.canAdd(i, d, r, t)) { st.add(i, od, orr, ot); continue; }
                delta += st.add(i, d, r, t);
                undo.clear();
                if (rng(100) < REP) delta += repair(r, d, p.los);
                if (delta <= 0 || rng.real() < exp(-delta / T)) {} else {
                    for (int q = (int)undo.size() - 1; q >= 0; q--) st.setNurse(undo[q].first / I.NS, undo[q].first % I.NS, undo[q].second);
                    st.remove(i); st.add(i, od, orr, ot); }
            }
        } else if (mv < B2) {
            // swap two patients' rooms (or rooms+ot)
            int i = rng(I.P), j = rng(I.P);
            if (i == j || st.adm[i] < 0 || st.adm[j] < 0) continue;
            int di = st.adm[i], ri = st.room[i], ti = st.ot[i], dj = st.adm[j], rj = st.room[j], tj = st.ot[j];
            bool swapDay = rng(2);
            int ndi = swapDay ? dj : di, ndj = swapDay ? di : dj;
            int nri = rj, nrj = ri;
            if (swapDay && rng(2)) { nri = ri; nrj = rj; }
            if (ndi == di && nri == ri) continue;
            delta = st.remove(i) + st.remove(j);
            bool ok = false;
            if (st.canAdd(i, ndi, nri, ti)) {
                delta += st.add(i, ndi, nri, ti);
                if (st.canAdd(j, ndj, nrj, tj)) { delta += st.add(j, ndj, nrj, tj); ok = true; }
                else st.remove(i);
            }
            undo.clear();
            if (ok && rng(100) < REP) { delta += repair(nri, ndi, I.per[i].los); delta += repair(nrj, ndj, I.per[j].los); }
            if (ok && (delta <= 0 || rng.real() < exp(-delta / T))) {}
            else {
                for (int q = (int)undo.size() - 1; q >= 0; q--) st.setNurse(undo[q].first / I.NS, undo[q].first % I.NS, undo[q].second);
                if (ok) { st.remove(i); st.remove(j); }
                st.add(i, di, ri, ti); st.add(j, dj, rj, tj);
            }
        } else if (mv < B3) {
            int r = rng(I.R), s = rng(I.NS);
            auto& W = I.workN[s];
            if (W.size() < 2) continue;
            int n2 = W[rng(W.size())];
            int n1 = st.nurseOf[r * I.NS + s];
            if (n1 == n2) continue;
            delta = st.setNurse(r, s, n2);
            if (delta <= 0 || rng.real() < exp(-delta / T)) {} else st.setNurse(r, s, n1);
        } else if (mv < B4) {
            int s = rng(I.NS), r1 = rng(I.R), r2 = rng(I.R);
            int n1 = st.nurseOf[r1 * I.NS + s], n2 = st.nurseOf[r2 * I.NS + s];
            if (n1 == n2) continue;
            delta = st.setNurse(r1, s, n2) + st.setNurse(r2, s, n1);
            if (delta <= 0 || rng.real() < exp(-delta / T)) {} else { st.setNurse(r1, s, n1); st.setNurse(r2, s, n2); }
        } else {
            // block: assign nurse n to room r on consecutive shifts where n works
            int r = rng(I.R), s = rng(I.NS);
            auto& W = I.workN[s];
            if (W.size() < 2) continue;
            int n = W[rng(W.size())];
            int len = 2 + rng(8);
            undo.clear(); delta = 0;
            int cnt = 0;
            for (int ss = s; ss < I.NS && cnt < len; ss++) {
                if (I.maxl[n][ss] < 0) continue;
                int o = st.nurseOf[r * I.NS + ss];
                if (o == n) { cnt++; continue; }
                undo.push_back({r * I.NS + ss, o});
                delta += st.setNurse(r, ss, n); cnt++;
            }
            if (undo.empty()) continue;
            if (delta <= 0 || rng.real() < exp(-delta / T)) {}
            else for (int q = (int)undo.size() - 1; q >= 0; q--) st.setNurse(undo[q].first / I.NS, undo[q].first % I.NS, undo[q].second);
        }
        if (st.cost < R.cost) save();
    }
    ll fc = fullCost(st);
    if (fc != st.cost) fprintf(stderr, "[t%d] MISMATCH inc=%lld full=%lld\n", tid, st.cost, fc);
    fprintf(stderr, "[t%d] iters=%lld best=%lld\n", tid, it, R.cost);
}

void writeSol(const Result& R, const string& fn) {
    json out; out["patients"] = json::array();
    for (int i = 0; i < I.P; i++) {
        json jp; jp["id"] = I.per[i].id;
        if (R.adm[i] < 0) jp["admission_day"] = "none";
        else { jp["admission_day"] = R.adm[i]; jp["room"] = I.roomId[R.room[i]]; jp["operating_theater"] = I.otId[R.ot[i]]; }
        out["patients"].push_back(jp);
    }
    out["nurses"] = json::array();
    for (int n = 0; n < I.N; n++) {
        json jn; jn["id"] = I.nurseId[n]; jn["assignments"] = json::array();
        for (int s = 0; s < I.NS; s++) {
            if (I.maxl[n][s] < 0) continue;
            json a; a["day"] = s / I.S; a["shift"] = I.shiftName[s % I.S]; a["rooms"] = json::array();
            for (int r = 0; r < I.R; r++) if (R.nurseOf[r * I.NS + s] == n) a["rooms"].push_back(I.roomId[r]);
            jn["assignments"].push_back(a);
        }
        out["nurses"].push_back(jn);
    }
    ofstream f(fn); f << out.dump(1) << endl;
}

int main(int argc, char** argv) {
    T0 = chrono::steady_clock::now();
    if (argc < 5) { fprintf(stderr, "usage: %s inst sol time seed\n", argv[0]); return 1; }
    double tl = atof(argv[3]); uint64_t seed = strtoull(argv[4], 0, 10);
    readInst(argv[1]);
    double tEnd = max(0.5, min(tl - 1.5, tl * 0.97));
    int NT = (int)envd("NT", 4);
    vector<Result> res(NT);
    vector<thread> th;
    for (int t = 0; t < NT; t++) th.emplace_back(runSA, t, seed * 1000 + t + 1, tEnd, ref(res[t]));
    for (auto& x : th) x.join();
    int b = 0; for (int t = 1; t < NT; t++) if (res[t].cost < res[b].cost) b = t;
    fprintf(stderr, "best=%lld (thread %d) time=%.2f\n", res[b].cost, b, elapsed());
    writeSol(res[b], argv[2]);
    return 0;
}
