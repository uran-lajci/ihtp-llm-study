#!/usr/bin/env python3
"""Independent check of an IHTP solution, written from the problem description, not from the validator.

The development agent learned the rules from IHTP_Validator.cc, so a gap in the validator could in
principle be exploited by its solvers. This evaluator re-implements the constraints and costs from
"The Integrated Healthcare Timetabling Competition 2024 - Problem description and rules" (version of
10 January 2025, Sections 2.1-2.4 and Appendix A) without reference to the validator's code.

Interpretation, from the description:
  - The stay of a patient admitted on day a with length of stay l covers days a .. a+l-1; its workload
    and skill vectors start at the early shift of day a (index 3*(d-a)+s). Occupants are present from
    day 0 with vectors starting at day 0. Nothing is counted after the end of the horizon (Sec. 2.4).
  - Hard: H1 gender mix, H2 incompatible room, H3 surgeon overtime, H4 OT overtime, H5 mandatory
    unscheduled, H6 admission day (release <= a <= due for mandatory, release <= a <= D-1 for optional),
    H7 room capacity, nurse working on a shift outside the roster, occupied room without a nurse.
  - Soft (weighted): S1 max age-group difference per room and day, S2 skill shortfall per patient and
    shift, S3 distinct nurses per patient (occupants included), S4 workload above the nurse's maximum
    per shift, S5 open OTs per day, S6 surgeon OTs per day beyond the first, S7 admission delay,
    S8 optional patients not admitted.
  - Structure: no patient listed twice, known ids, an admitted patient has a room and an OT, at most
    one nurse per room and shift (Sec. 2.2). Any structural error counts as a violation. A patient
    left out of the solution is not admitted (H5 if mandatory, S8 if optional).

Hard violations are counted as in this script (not necessarily as the validator counts them); only
feasibility (zero or not) and the eight cost components are compared with the validator.

usage: independent_check.py <instance.json> <solution.json> [<validator output>]
       With a validator output, compares feasibility and every cost component; exit code 1 on any
       difference.
"""
import collections
import json
import re
import sys

COSTS = [("RoomAgeMix", "room_mixed_age"), ("RoomSkillLevel", "room_nurse_skill"),
         ("ContinuityOfCare", "continuity_of_care"), ("ExcessiveNurseWorkload", "nurse_eccessive_workload"),
         ("OpenOperatingTheater", "open_operating_theater"), ("SurgeonTransfer", "surgeon_transfer"),
         ("PatientDelay", "patient_delay"), ("ElectiveUnscheduledPatients", "unscheduled_optional")]


def evaluate(inst, sol):
    """Returns (hard violation counts, unweighted soft costs, weighted total, structural errors)."""
    D = inst["days"]
    shifts = inst["shift_types"]
    S = len(shifts)
    age = {g: k for k, g in enumerate(inst["age_groups"])}
    rooms = {r["id"]: r["capacity"] for r in inst["rooms"]}
    ots = {t["id"]: t["availability"] for t in inst["operating_theaters"]}
    surgeons = {s["id"]: s["max_surgery_time"] for s in inst["surgeons"]}
    nurses = {n["id"]: n for n in inst["nurses"]}
    patients = {p["id"]: p for p in inst["patients"]}
    errors = []
    hard = collections.Counter()
    soft = collections.Counter()

    # Patient decisions
    seen = collections.Counter(p.get("id") for p in sol.get("patients", []))
    for pid, k in seen.items():
        if pid not in patients:
            errors.append(f"unknown patient {pid}")
        elif k > 1:
            errors.append(f"patient {pid} listed {k} times")
    # The format (Appendix A) does not require every patient to be listed; a patient left out is
    # not admitted, which the published solutions for i13 and i16 rely on.
    for pid, p in patients.items():
        if pid not in seen:
            if p["mandatory"]:
                hard["MandatoryUnscheduledPatients"] += 1
            else:
                soft["ElectiveUnscheduledPatients"] += 1
    stays = []          # (id, gender, age, first day, length, workload, skill, room)
    surgeon_load = collections.Counter()
    ot_load = collections.Counter()
    surgeon_ots = collections.defaultdict(set)
    for sp in sol.get("patients", []):
        p = patients.get(sp.get("id"))
        if p is None:
            continue
        a = sp.get("admission_day")
        if a == "none" or a is None:
            if p["mandatory"]:
                hard["MandatoryUnscheduledPatients"] += 1
            else:
                soft["ElectiveUnscheduledPatients"] += 1
            continue
        if not isinstance(a, int):
            errors.append(f"patient {p['id']}: admission day {a!r}")
            continue
        due = p["surgery_due_day"] if p["mandatory"] else D - 1
        if not (p["surgery_release_day"] <= a <= due and a <= D - 1):
            hard["AdmissionDay"] += 1
        soft["PatientDelay"] += max(0, a - p["surgery_release_day"])
        r, t = sp.get("room"), sp.get("operating_theater")
        if r not in rooms:
            errors.append(f"patient {p['id']}: room {r!r}")
            continue
        if t not in ots:
            errors.append(f"patient {p['id']}: operating theater {t!r}")
            continue
        if r in p["incompatible_room_ids"]:
            hard["PatientRoomCompatibility"] += 1
        if a < D:
            surgeon_load[p["surgeon_id"], a] += p["surgery_duration"]
            ot_load[t, a] += p["surgery_duration"]
            surgeon_ots[p["surgeon_id"], a].add(t)
        stays.append((p["id"], p["gender"], age[p["age_group"]], a, p["length_of_stay"],
                      p["workload_produced"], p["skill_level_required"], r))
    for o in inst["occupants"]:
        stays.append((o["id"], o["gender"], age[o["age_group"]], 0, o["length_of_stay"],
                      o["workload_produced"], o["skill_level_required"], o["room_id"]))

    # Surgical case planning
    for (s, d), load in surgeon_load.items():
        if load > surgeons[s][d]:
            hard["SurgeonOvertime"] += 1
    for (t, d), load in ot_load.items():
        if load > ots[t][d]:
            hard["OperatingTheaterOvertime"] += 1
    soft["OpenOperatingTheater"] = len(ot_load)
    soft["SurgeonTransfer"] = sum(len(v) - 1 for v in surgeon_ots.values())

    # Room occupancy per day (within the horizon)
    occ = collections.defaultdict(list)      # (room, day) -> [stay]
    for st in stays:
        _, _, _, a, los, _, _, r = st
        for d in range(a, min(a + los, D)):
            occ[r, d].append(st)
    for (r, d), group in occ.items():
        if len(group) > rooms[r]:
            hard["RoomCapacity"] += 1
        if len({g[1] for g in group}) > 1:
            hard["RoomGenderMix"] += 1
        ages = [g[2] for g in group]
        soft["RoomAgeMix"] += max(ages) - min(ages)

    # Nurse-to-room assignment
    roster = {(n["id"], w["day"], w["shift"]): w["max_load"] for n in inst["nurses"] for w in n["working_shifts"]}
    room_nurse = {}                          # (room, day, shift index) -> nurse
    nurse_rooms = collections.defaultdict(list)
    for sn in sol.get("nurses", []):
        nid = sn.get("id")
        if nid not in nurses:
            errors.append(f"unknown nurse {nid!r}")
            continue
        for asg in sn.get("assignments", []):
            d, sh = asg.get("day"), asg.get("shift")
            if sh not in shifts or not isinstance(d, int) or not 0 <= d < D:
                errors.append(f"nurse {nid}: shift {d!r}/{sh!r}")
                continue
            if (nid, d, sh) not in roster and asg.get("rooms"):
                hard["NursePresence"] += 1
            for r in asg.get("rooms", []):
                if r not in rooms:
                    errors.append(f"nurse {nid}: room {r!r}")
                    continue
                key = (r, d, shifts.index(sh))
                if key in room_nurse and room_nurse[key] != nid:
                    errors.append(f"room {r} day {d} {sh}: two nurses")
                room_nurse[key] = nid
                nurse_rooms[nid, d, sh].append(r)
    care = collections.defaultdict(set)      # stay id -> distinct nurses
    for (r, d), group in occ.items():
        for s in range(S):
            nid = room_nurse.get((r, d, s))
            if nid is None:
                hard["UncoveredRoom"] += 1
                continue
            for st in group:
                pid, _, _, a, _, _, skill, _ = st
                soft["RoomSkillLevel"] += max(0, skill[S * (d - a) + s] - nurses[nid]["skill_level"])
                care[pid].add(nid)
    soft["ContinuityOfCare"] = sum(len(v) for v in care.values())
    for (nid, d, sh), rs in nurse_rooms.items():
        s = shifts.index(sh)
        load = sum(st[5][S * (d - st[3]) + s] for r in rs for st in occ.get((r, d), []))
        soft["ExcessiveNurseWorkload"] += max(0, load - roster.get((nid, d, sh), 0))

    w = inst["weights"]
    total = sum(w[key] * soft[name] for name, key in COSTS)
    return hard, soft, total, errors


def parse_validator(text):
    viol = int(re.search(r"Total violations = (\d+)", text).group(1))
    cost = int(re.search(r"Total cost = (\d+)", text).group(1))
    comp = {}
    for name, _ in COSTS:
        m = re.search(name + r"\.+\s*\d+\s*\(\s*\d+\s*X\s*(\d+)\)", text)
        # The description's example calls S5 OpenOperatingRoom; the validator prints OpenOperatingTheater.
        if m is None and name == "OpenOperatingTheater":
            m = re.search(r"OpenOperating\w+\.+\s*\d+\s*\(\s*\d+\s*X\s*(\d+)\)", text)
        comp[name] = int(m.group(1))
    return viol, cost, comp


def main():
    inst = json.load(open(sys.argv[1]))
    sol = json.load(open(sys.argv[2]))
    hard, soft, total, errors = evaluate(inst, sol)
    nviol = sum(hard.values()) + len(errors)
    print(f"violations {nviol}" + "".join(f" {k}={v}" for k, v in sorted(hard.items()) if v))
    for e in errors[:20]:
        print("  error:", e)
    print("costs", " ".join(f"{name}={soft[name]}" for name, _ in COSTS))
    print("total", total)
    if len(sys.argv) > 3:
        vviol, vcost, vcomp = parse_validator(open(sys.argv[3]).read())
        diffs = [f"{n}: here {soft[n]}, validator {vcomp[n]}" for n, _ in COSTS if soft[n] != vcomp[n]]
        if (nviol == 0) != (vviol == 0):
            diffs.append(f"feasibility: here {nviol} violations, validator {vviol}")
        if total != vcost:
            diffs.append(f"total: here {total}, validator {vcost}")
        print("AGREE" if not diffs else "DIFFER: " + "; ".join(diffs))
        sys.exit(1 if diffs else 0)


if __name__ == "__main__":
    main()
