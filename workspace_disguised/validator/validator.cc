// Solution validator for the scheduling problem described in problem/description.pdf
// Compile with: g++ -O2 -std=c++20 -Iinclude validator/validator.cc -o validator_bin
// Run with:     ./validator_bin <instance_file> <solution_file> [verbose]


#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <stdexcept>
#include "json.hpp"

using namespace std; 

enum class Kind { A, B };

class Holdover
{
 public: 
  string id; 
  Kind kind;
  int grade;
  int days_in_bay;
  vector<int> effort_required;
  vector<int> level_required;
  int assigned_bay = -1;
};

class Job: public Holdover
{
 public: 
  bool mandatory;
  int release_day;
  int due_day;
  int inspection_duration;
  int inspector;
  vector<bool> incompatible_bays;
};

class Inspector
{
 public: 
  string id;
  vector<int> max_inspection_time;
};

class Rig
{
 public: 
  string id;
  vector<int> availability;
};

class Bay
{
 public: 
  string id;
  int capacity;
};

class Worker
{
 public: 
  string id;
  int level;
  vector<int> working_shifts; // list of working shifts
  vector<bool> is_working_in_shift; // for all shift
  vector<int> max_loads; // for all shifts (0 when absent)
};

class SP_Input
{
 public:
  SP_Input(string file_name);
  int Days() const { return days; }
  int ShiftsPerDay() const { return shifts_per_day; }
  int Shifts() const { return shifts; }
  int Jobs() const { return jobs; }
  int Holdovers() const {return holdovers; }
  int Levels() const { return levels; }
  int Grades() const { return grades; }
  int Inspectors() const { return inspectors; }
  int Rigs() const { return rigs; }
  int Bays() const { return bays; }
  int Workers() const { return workers; }

// Workers
  string WorkerId(int n) const { return workers_vect[n].id; }
  int WorkerLevel(int n) const { return workers_vect[n].level; }
  bool IsWorkerWorkingInShift(int n, int s) const { return workers_vect[n].is_working_in_shift[s]; }
  int WorkerWorkingShifts(int n) const { return workers_vect[n].working_shifts.size(); }
  int WorkerWorkingShift(int n, int i) const { return workers_vect[n].working_shifts[i]; }
  int AvailableWorkers(int s) const { return available_workers[s].size(); }
  int AvailableWorker(int s, int i) const { return available_workers[s][i]; }
  int WorkerMaxLoad(int n, int s) const { return workers_vect[n].max_loads[s]; }

//Holdovers
  string HoldoverId(int p) const { return holdovers_vect[p].id; }
  Kind HoldoverKind(int p) const { return holdovers_vect[p].kind; }
  int HoldoverGrade(int p) const { return holdovers_vect[p].grade; }
  int HoldoverDaysInBay(int p) const { return holdovers_vect[p].days_in_bay; }
  int HoldoverBay(int p) const {return holdovers_vect[p].assigned_bay; }
  int HoldoverLevelRequired (int p, int s) const  { return holdovers_vect[p].level_required[s]; }
  int HoldoverEffortRequired (int p, int s) const { return holdovers_vect[p].effort_required[s]; }
  int HoldoversPresent(int r,int d) const {return bay_day_fixed_list[r][d].size();}
  int HoldoverPresence(int r,int d,int i) const{return bay_day_fixed_list[r][d][i];}

// Jobs
  string JobId(int p) const { return jobs_vect[p].id; }
  Kind JobKind(int p) const { return jobs_vect[p].kind; }
  int JobReleaseDay(int p) const { return jobs_vect[p].release_day; }
  int JobGrade(int p) const { return jobs_vect[p].grade; }
  int JobDaysInBay(int p) const { return jobs_vect[p].days_in_bay; }
  int JobDueDay(int p) const { return jobs_vect[p].due_day; }
  int JobLastPossibleDay(int p) const { return JobMandatory(p) ? jobs_vect[p].due_day : days-1; }
  int JobInspectionDuration(int p) const { return jobs_vect[p].inspection_duration; }
  int JobInspector(int p) const { return jobs_vect[p].inspector; }
  bool JobMandatory(int p) const { return jobs_vect[p].mandatory; }
  bool IncompatibleBay(int p, int r) const { return jobs_vect[p].incompatible_bays[r]; }
  int JobLevelRequired(int p, int s) const  { return jobs_vect[p].level_required[s]; }
  int JobEffortRequired(int p, int s) const { return jobs_vect[p].effort_required[s]; }

// Bays
  string BayId(int r) const { return bays_vect[r].id; }
  int BayCapacity(int r) const { return bays_vect[r].capacity; }

// Rig and inspectors
  string RigId(int t) const { return rigs_vect[t].id; }
  string InspectorId(int u) const { return inspectors_vect[u].id; }
  int RigAvailability(int t, int d) const { return rigs_vect[t].availability[d]; }
  int InspectorMaxInspectionTime(int s, int d) const { return inspectors_vect[s].max_inspection_time[d]; }
  string ShiftName(int s) const { return shift_names[s]; }
  string ShiftDescription(int s) const;  
  int Weight(int c) const { return weights[c]; }

  int FindGrade(string grade_name) const;
  int FindInspector(string inspector_id) const;
  int FindShift(string shift_name) const;
  int FindBay(string bay_name) const;
  int FindRig(string rig_name) const;
  int FindJob(string job_id) const;
  int FindWorker(string worker_id) const;

 private:
  int days;
  int shifts_per_day;
  int shifts;
  int jobs;
  int holdovers;
  int levels;
  int grades;
  int inspectors;
  int rigs;
  int bays;
  int workers;
  const int SOFT_COST_COMPONENTS = 8;
  
  vector<Job> jobs_vect;
  vector<Holdover> holdovers_vect;
  vector<Inspector> inspectors_vect;
  vector<Rig> rigs_vect;
  vector<Bay> bays_vect;
  vector<Worker> workers_vect; 
  vector<string> shift_names, grade_names;
  vector<vector<vector<int>>> bay_day_fixed_list;
  vector<vector<int>> available_workers;  // list of available workers per shift
  vector<int> weights;

  void ResizeDataStructures();
};

class SP_Output
{
 public:
  SP_Output(const SP_Input& my_in, string file_name, bool verbose);
  void ReadJSON(string file_name);
  void AssignJob(int p, int d, int r, int t);
  void AssignWorker(int n, int r, int s);
  void UpdatewithHoldoversInfo();
  void Reset();

  // Getters
  bool ScheduledJob(int p) const { return start_day[p] != -1; }
  int StartDay(int p) const { return start_day[p]; }
  int InspectorDayLoad(int s, int d) const { return inspector_day_load[s][d]; }
  int RigDayLoad(int s, int d) const { return rig_day_load[s][d]; }
  int BayDayBJobs(int r, int d) const { return bay_day_b_jobs[r][d]; }
  int BayDayAJobs(int r, int d) const { return bay_day_a_jobs[r][d]; }
  int BayDayLoad(int r, int d) const { return bay_day_job_list[r][d].size(); }
  int BayDayJob(int r, int d, int i) const { return bay_day_job_list[r][d][i]; }
  int WorkerShiftLoad(int n, int s) const { return worker_shift_load[n][s]; }
  int InspectorDayRigCount(int s, int d, int t) const { return inspector_day_rig_count[s][d][t]; }

  // Costs and Constraints
  // SCP (inspection case planning)
  int RigOvertime() const;  
  int InspectorOvertime() const;  
  int MandatoryUnscheduledJobs() const;  
  int OptionalUnscheduledJobs() const; 
  int JobDelay() const;
  int OpenRig() const;
  int InspectorTransfer() const;
  int StartDay() const;
  // PAS (job start scheduling) 
  int BayCapacity() const; 
  int BayKindMix() const; 
  int JobBayCompatibility() const; 
  int BayGradeMix() const; 
  // NRA (worker to bay assignment)
  int BayLevel() const; 
  int WorkerPresence() const; 
  int UncoveredBay() const; 
  int ExcessiveWorkerEffort() const;
  int WorkerContinuity() const;

  int CountDistinctWorkers(int p) const;
  int CountHoldoverWorkers(int o) const;

  void PrintCosts() const;
 private:
  const SP_Input& in;
  const bool VERBOSE;

  // job data
  vector<int> start_day;  // -1 for jobs postponed
  vector<int> bay;
  vector<int> assigned_rig;

  // job data (redundant)
  vector<vector<int>> job_shift_worker; // worker assigned to the job in the shift
  // bay data (redundant)
  vector<vector<vector<int>>> bay_day_job_list;
  vector<vector<int>> bay_day_b_jobs, bay_day_a_jobs;

  // worker data
  vector<vector<int>> bay_shift_worker; // worker assigned to the bay in the sifht
  vector<vector<vector<int>>> worker_shift_bay_list; // list of bays assigned to the worker in the shift 
  vector<vector<int>> worker_shift_load;
  
  // rigs and inspectors (redundant)
  vector<vector<vector<int>>> rig_day_job_list;
  vector<vector<int>> rig_day_load, inspector_day_load;
  vector<vector<vector<int>>> inspector_day_rig_count; // number of operations per inspector per day per rig
};

SP_Input::SP_Input(string file_name)
  : weights(SOFT_COST_COMPONENTS) 
{
  unsigned i;
  int d, f, p, n, ag, sn, s, r, rg;
  nlohmann::json j_in, j_f, j_p, j_r, j_s, j_rig, j_n;
  ifstream is(file_name);
  
  if(!is)
    throw invalid_argument("Cannot open input file " + file_name);
  is >> j_in;
  
  weights[0] = j_in["weights"]["bay_mixed_grade"];
  weights[1] = j_in["weights"]["bay_worker_level"];
  weights[2] = j_in["weights"]["worker_continuity"];
  weights[3] = j_in["weights"]["worker_excess_effort"];
  weights[4] = j_in["weights"]["open_rig"];
  weights[5] = j_in["weights"]["inspector_transfer"];
  weights[6] = j_in["weights"]["job_delay"];
  weights[7] = j_in["weights"]["unscheduled_optional"];

  days = j_in["days"];
  shifts_per_day = j_in["shift_types"].size();
  shifts = days * shifts_per_day;
  levels = j_in["levels"];
  holdovers = j_in["holdovers"].size();
  jobs = j_in["jobs"].size();
  inspectors = j_in["inspectors"].size();
  rigs = j_in["rigs"].size();
  bays = j_in["bays"].size();
  workers = j_in["workers"].size();
  grades = j_in["grades"].size();

  ResizeDataStructures();
  
  for (sn = 0; sn < shifts_per_day; sn++)
    shift_names[sn] =  j_in["shift_types"][sn];
  for (ag = 0; ag < grades; ag++)
    grade_names[ag] = j_in["grades"][ag];

  for (s = 0; s < inspectors; s++)
  {
    j_s = j_in["inspectors"][s];
    inspectors_vect[s].id = j_s["id"];
    for (d = 0; d < days; d++)
      inspectors_vect[s].max_inspection_time[d] = j_s["max_inspection_time"][d];
  }

  for (rg = 0; rg < rigs; rg++)
  {
    j_rig = j_in["rigs"][rg];
    rigs_vect[rg].id = j_rig["id"];
    for (d = 0; d < days; d++)
      rigs_vect[rg].availability[d] = j_rig["availability"][d];
  }
  for (r = 0; r < bays; r++)
  { // bays must be read before jobs, due to incompatibilities
    j_r = j_in["bays"][r];
    bays_vect[r].id = j_r["id"];
    bays_vect[r].capacity = j_r["capacity"];
  }
  bay_day_fixed_list.resize(bays,vector<vector<int>>(days));
  for (f = 0; f < holdovers; f++){
    j_f = j_in["holdovers"][f];
    holdovers_vect[f].id = j_f["id"];
    if (j_f["kind"] == "A")
      holdovers_vect[f].kind = Kind::A;
    else
      holdovers_vect[f].kind = Kind::B;
    holdovers_vect[f].grade = FindGrade(j_f["grade"]);
    holdovers_vect[f].days_in_bay = j_f["days_in_bay"];
    holdovers_vect[f].effort_required.resize(holdovers_vect[f].days_in_bay * shifts_per_day);
    holdovers_vect[f].level_required.resize(holdovers_vect[f].days_in_bay * shifts_per_day);
    for (s = 0; s < holdovers_vect[f].days_in_bay * shifts_per_day; s++)
    {
      holdovers_vect[f].effort_required[s] = j_f["effort_required"][s];
      holdovers_vect[f].level_required[s] = j_f["level_required"][s];
    } 
    r = FindBay(j_f["bay_id"]);
    holdovers_vect[f].assigned_bay = r;
    for(d = 0; d < holdovers_vect[f].days_in_bay; d++)
      bay_day_fixed_list[r][d].push_back(f);
  }
  
  for (p = 0; p < jobs; p++)
  {
    j_p = j_in["jobs"][p];
    jobs_vect[p].id = j_p["id"];
    jobs_vect[p].mandatory = j_p["mandatory"];
    if (j_p["kind"] == "A")
      jobs_vect[p].kind = Kind::A;
    else
      jobs_vect[p].kind = Kind::B;
    jobs_vect[p].grade = FindGrade(j_p["grade"]);

    jobs_vect[p].days_in_bay = j_p["days_in_bay"];
    jobs_vect[p].release_day = j_p["release_day"];
    if (jobs_vect[p].mandatory)
      jobs_vect[p].due_day = j_p["due_day"];
    else
      jobs_vect[p].due_day = -1;
    jobs_vect[p].inspection_duration = j_p["inspection_duration"];
    jobs_vect[p].inspector = FindInspector(j_p["inspector_id"]);

    if (!j_p["incompatible_bay_ids"].is_null())
    {
      for (i = 0; i < j_p["incompatible_bay_ids"].size(); i++)
      {
        r = FindBay(j_p["incompatible_bay_ids"][i]);
        jobs_vect[p].incompatible_bays[r] = true;
      }
    }
    jobs_vect[p].effort_required.resize(jobs_vect[p].days_in_bay * shifts_per_day);
    jobs_vect[p].level_required.resize(jobs_vect[p].days_in_bay * shifts_per_day);
    for (s = 0; s < jobs_vect[p].days_in_bay * shifts_per_day; s++)
    {
      jobs_vect[p].effort_required[s] = j_p["effort_required"][s];
      jobs_vect[p].level_required[s] = j_p["level_required"][s];
    }  
  } 

  for (n = 0; n < workers; n++)
  {
    j_n = j_in["workers"][n];
    workers_vect[n].id = j_n["id"];
    workers_vect[n].level = j_n["level"];
    for (i = 0; i <  j_n["working_shifts"].size(); i++)
    { // compute the global shift index from the day and the shift
      s = static_cast<int>(j_n["working_shifts"][i]["day"]) * shifts_per_day + FindShift(j_n["working_shifts"][i]["shift"]);
      workers_vect[n].working_shifts.push_back(s);
      workers_vect[n].is_working_in_shift[s] = true;
      workers_vect[n].max_loads[s] = j_n["working_shifts"][i]["max_load"];
      available_workers[s].push_back(n);
    }
  }
}

void SP_Input::ResizeDataStructures()
{
  int p, n, s, rg;
  holdovers_vect.resize(holdovers);
  jobs_vect.resize(jobs);
  for (p = 0; p < jobs; p++)
    jobs_vect[p].incompatible_bays.resize(bays,false);
  inspectors_vect.resize(inspectors);
  for (s = 0; s < inspectors; s++)
    inspectors_vect[s].max_inspection_time.resize(days);
  rigs_vect.resize(rigs);
  for (rg = 0; rg < rigs; rg++)
    rigs_vect[rg].availability.resize(days);
  bays_vect.resize(bays);
  workers_vect.resize(workers);  
  for (n = 0; n < workers; n++)
  {
    workers_vect[n].is_working_in_shift.resize(shifts, false);
    workers_vect[n].max_loads.resize(shifts, 0);
  }
  available_workers.resize(shifts);
  shift_names.resize(shifts_per_day);
  grade_names.resize(grades);
}

int SP_Input::FindGrade(string grade_name) const
{
  for (int i = 0; i < grades; i++)
    if (grade_name == grade_names[i])
      return i;
  throw invalid_argument("Unknown grade group name");
  return -1;          
}

int SP_Input::FindInspector(string inspector_id) const
{
  for (int i = 0; i < inspectors; i++)
    if (inspector_id == inspectors_vect[i].id)
      return i;
  throw invalid_argument("Unknown inspector id");
  return -1;          
}

int SP_Input::FindShift(string shift_name) const
{
  for (int i = 0; i < shifts_per_day; i++)
    if (shift_name == shift_names[i])
      return i;
  throw invalid_argument("Unknown shift name");
  return -1;          
}

string SP_Input::ShiftDescription(int s) const
{
  stringstream ss;
  ss << s << " (day" << s/shifts_per_day << "@" << shift_names[s%shifts_per_day] << ")";
  return ss.str();
}

int SP_Input::FindBay(string bay_name) const
{
  for (int i = 0; i < bays; i++)
    if (bay_name == bays_vect[i].id)
      return i;
  throw invalid_argument("Unknown bay id " + bay_name);
  return -1;          
}

int SP_Input::FindRig(string rig_name) const
{
  for (int i = 0; i < rigs; i++)
    if (rig_name == rigs_vect[i].id)
      return i;
  throw invalid_argument("Unknown bay id " + rig_name);
  return -1;          
}

int SP_Input::FindJob(string job_id) const
{
  for (int i = 0; i < jobs; i++)
    if (job_id == jobs_vect[i].id)
      return i;
  throw invalid_argument("Unknown job id " + job_id);
  return -1;          
}

int SP_Input::FindWorker(string worker_id) const
{
  for (int i = 0; i < workers; i++)
    if (worker_id == workers_vect[i].id)
      return i;
  throw invalid_argument("Unknown worker id " + worker_id);
  return -1;          
}

SP_Output::SP_Output(const SP_Input& my_in, string file_name, bool verbose)
  : in(my_in), VERBOSE(verbose), start_day(in.Jobs(),-1), bay(in.Jobs(),-1), 
   assigned_rig(in.Jobs(),-1),
   job_shift_worker(in.Jobs()+in.Holdovers()),
   bay_day_job_list(in.Bays(), vector<vector<int>>(in.Days())),
   bay_day_b_jobs(in.Bays(), vector<int>(in.Days(),0)),
   bay_day_a_jobs(in.Bays(), vector<int>(in.Days(),0)),
   bay_shift_worker(in.Bays(),vector<int>(in.Shifts(),-1)),
   worker_shift_bay_list(in.Workers(),vector<vector<int>>(in.Shifts())),
   worker_shift_load(in.Workers(),vector<int>(in.Shifts(),0)),
   rig_day_job_list(in.Rigs(),vector<vector<int>>(in.Days())),
   rig_day_load(in.Rigs(), vector<int>(in.Days(),0)),
   inspector_day_load(in.Inspectors(), vector<int>(in.Days(),0)),
   inspector_day_rig_count(in.Inspectors(), vector<vector<int>>(in.Days(), vector<int>(in.Rigs(),0)))
{
  for (int p = 0; p < in.Jobs()+in.Holdovers(); p++)
    if(p < in.Jobs())
      job_shift_worker[p].resize(in.JobDaysInBay(p)*in.ShiftsPerDay(),-1);
    else
      job_shift_worker[p].resize(in.HoldoverDaysInBay(p-in.Jobs())*in.ShiftsPerDay(),-1);

  ReadJSON(file_name);
}

void SP_Output::ReadJSON(string file_name)
{
	nlohmann::json j_sol, j_p, j_n;
	unsigned i, j, p, n, cn;
	int d, s, r, t;
	string job_id, worker_id, bay_id, rig_id, shift_name;
	ifstream is(file_name);

	if(!is)
    throw invalid_argument("Cannot open solution file " + file_name);
  is >> j_sol;
	Reset();
	for (i = 0; i < j_sol["jobs"].size(); i++)
	{
	  j_p = j_sol["jobs"][i];
	  if (j_p["start_day"] != "none")
	  {
	    job_id = j_p["id"];
		  p = in.FindJob(job_id);
      if (ScheduledJob(p))
      {
        stringstream ss;
        ss << "Job " << p << " assigned twice in the solution";
        throw invalid_argument(ss.str());
      }
		  d = j_p["start_day"];
      bay_id = j_p["bay"];
		  r = in.FindBay(bay_id);
      rig_id = j_p["rig"];
		  t = in.FindRig(rig_id);
		  AssignJob(p,d,r,t);
	  }		  
	}
	for (n = 0; n < j_sol["workers"].size(); n++)
	{
	  j_n = j_sol["workers"][n];
	  worker_id = j_n["id"];	
    cn=in.FindWorker(worker_id);
	  for (i = 0; i < j_n["assignments"].size(); i++)
	  {
		  d = j_n["assignments"][i]["day"];
		  shift_name = j_n["assignments"][i]["shift"];
		  s = d * in.ShiftsPerDay() + in.FindShift(shift_name);
		  for (j = 0; j < j_n["assignments"][i]["bays"].size(); j++)
		  {
			  bay_id = j_n["assignments"][i]["bays"][j];
			  r = in.FindBay(bay_id);
			  AssignWorker(cn,r,s);
		  }
	  }
	}
}

void SP_Output::Reset()
{
    int p, r, s, t, d, n;

    for (p = 0; p < in.Jobs(); p++)
    {
      start_day[p] = -1;
      bay[p] = -1;
      assigned_rig[p] = -1;
    }
    for (r = 0; r < in.Bays(); r++)
       for (s = 0; s < in.Shifts(); s++)
           bay_shift_worker[r][s] = -1;

    for (n = 0; n < in.Workers(); n++)
       for (s = 0; s < in.Shifts(); s++)
       {
           worker_shift_bay_list[n][s].clear();
           worker_shift_load[n][s] = 0;
       }

    for (r = 0; r < in.Bays(); r++)
       for (d = 0; d < in.Days(); d++)
       {
           bay_day_job_list[r][d].clear();
           bay_day_b_jobs[r][d] = 0;
           bay_day_a_jobs[r][d] = 0;
       }

    for (t = 0; t < in.Rigs(); t++)
       for (d = 0; d < in.Days(); d++)
       {
         rig_day_job_list[t][d].clear();
         rig_day_load[t][d] = 0;
       }
 
    for (s = 0; s < in.Inspectors(); s++)
       for (d = 0; d < in.Days(); d++)
       {
         inspector_day_load[s][d] = 0;
         for (t = 0; t < in.Rigs(); t++)
           inspector_day_rig_count[s][d][t] = 0;
       }
    for (p = 0; p < in.Jobs()+in.Holdovers(); p++)
      if(p<in.Jobs()){
       for(s=0;s<in.JobDaysInBay(p);s++)
        job_shift_worker[p][s]=-1;
      }
      else{
        for(s=0;s<in.HoldoverDaysInBay(p-in.Jobs());s++)
          job_shift_worker[p][s]=-1;
      }
  UpdatewithHoldoversInfo();
}

void SP_Output::AssignJob(int p, int ad, int r, int t)
{
  int d, s, s1, n, u;
  
  start_day[p] = ad;
  bay[p] = r;
  assigned_rig[p] = t;

  for (d = ad; d < min(in.Days(), ad + in.JobDaysInBay(p)); d++)
  {
    bay_day_job_list[r][d].push_back(p);
    if (in.JobKind(p) == Kind::A)
       bay_day_a_jobs[r][d]++;
    else
       bay_day_b_jobs[r][d]++;
    for (s = d * in.ShiftsPerDay(); s < (d+1) * in.ShiftsPerDay(); s++ )
    {
      n = bay_shift_worker[r][s];
	    if (n != -1)
	    {// reminder that job data is relative to the start, not absolute (s1 is s shifted to the start of p)
		    s1 = s - ad * in.ShiftsPerDay();
		    job_shift_worker[p][s1] = n;
        worker_shift_load[n][s]+= in.JobEffortRequired(p,s1);
	    }
    }
  }
  rig_day_job_list[t][ad].push_back(p);
  rig_day_load[t][ad] += in.JobInspectionDuration(p);
  u = in.JobInspector(p);
  inspector_day_load[u][ad] += in.JobInspectionDuration(p);
  inspector_day_rig_count[u][ad][t]++;
}

void SP_Output::AssignWorker(int n, int r, int s)
{
  int d, p, s1;
  unsigned i;
  if (!in.IsWorkerWorkingInShift(n,s))
  {
    stringstream ss;
    ss << "Assigning a non-working worker " << n << " to shift " << in.ShiftDescription(s);
    throw invalid_argument(ss.str());
  }
  bay_shift_worker[r][s] = n;
  worker_shift_bay_list[n][s].push_back(r);
  
  d = s/in.ShiftsPerDay();

  for (i = 0; i < bay_day_job_list[r][d].size(); i++)
  { // reminder that job_shift_worker is relative to the start, not absolute (s1 is s shifted to the start)
	  p = bay_day_job_list[r][d][i];
    if(p<in.Jobs())
    {
	    s1 = s - start_day[p] * in.ShiftsPerDay();
      worker_shift_load[n][s] += in.JobEffortRequired(p,s1);
    }
    else
    {
      s1 = s;
      worker_shift_load[n][s] += in.HoldoverEffortRequired(p-in.Jobs(),s);
    }
	  job_shift_worker[p][s1] = n;
  }
}

void SP_Output::UpdatewithHoldoversInfo()
{
  int offset = in.Jobs(), i, o, d, r;
  for(i = 0; i < in.Holdovers(); i++)
  {
    o = i + offset;
    r = in.HoldoverBay(i);
    for(d = 0; d < in.HoldoverDaysInBay(i); d++)
    {
      bay_day_job_list[r][d].push_back(o);
      if (in.HoldoverKind(i) == Kind::A)
        bay_day_a_jobs[r][d]++;
      else
        bay_day_b_jobs[r][d]++;
    }
  }
}

int SP_Output::RigOvertime() const
{
  int cost = 0, time;
  int p, t, d;
  unsigned i;
  for (t = 0; t < in.Rigs(); t++)
    for (d = 0; d < in.Days(); d++)
    {
      time = 0;
      for (i = 0; i < rig_day_job_list[t][d].size(); i++)
      {
        p = rig_day_job_list[t][d][i];
        time += in.JobInspectionDuration(p); 
      }
      if (time > in.RigAvailability(t,d))
	    { 
        cost += time - in.RigAvailability(t,d);
        if (VERBOSE)
          cout << "Rig " << in.RigId(t) << " has " << time - in.RigAvailability(t,d) << " minutes of overtime on day " << d << endl;
	    }
    }
  return cost;
}

int SP_Output::InspectorOvertime() const
{
  int cost = 0;
  int s, d;
  for (s = 0; s < in.Inspectors(); s++)
    for (d = 0; d < in.Days(); d++)
      if (inspector_day_load[s][d] > in.InspectorMaxInspectionTime(s,d))
      {
        cost += inspector_day_load[s][d] - in.InspectorMaxInspectionTime(s,d);
        if (VERBOSE)
          cout << "Inspector " << in.InspectorId(s) << " has " << inspector_day_load[s][d] - in.InspectorMaxInspectionTime(s,d) << " minutes of overtime on day " << d << endl;
      }
  return cost;
}

int SP_Output::InspectorTransfer() const
{
  int cost = 0, count;
  int s, d, t;
  for (s = 0; s < in.Inspectors(); s++)
    for (d = 0; d < in.Days(); d++)
    {
      count = 0;
      for (t = 0; t < in.Rigs(); t++)
        if (inspector_day_rig_count[s][d][t] > 0)
          count++;
      if (count > 1)
      {
        cost += (count - 1);
        if (VERBOSE)
          cout << "Inspector " << in.InspectorId(s) << " works on " << count << " distinct rigs" << endl;
      } 
    }
  return cost;
}

int SP_Output::MandatoryUnscheduledJobs() const
{
  int cost = 0;
  for (int p = 0; p < in.Jobs(); p++)
  {
    if (start_day[p] == -1 && in.JobMandatory(p))
    {
      cost++;
      if (VERBOSE)
        cout << "Mandatory job " << in.JobId(p) << " is unscheduled" << endl;
    } 
  }
  return cost;
}

int SP_Output::OptionalUnscheduledJobs() const
{
  int cost = 0;
  for (int p = 0; p < in.Jobs(); p++)
  {
    if (start_day[p] == -1 && !in.JobMandatory(p))
    {
      cost++;    
      if (VERBOSE)
        cout << "Optional job " << in.JobId(p) << " is unscheduled" << endl;
    }
  }
  return cost;
}

int SP_Output::JobDelay() const
{
  int cost = 0;

  for (int p = 0; p < in.Jobs(); p++)
  {
    if (start_day[p] != -1 && start_day[p] > in.JobReleaseDay(p))
    {
      cost += start_day[p] - in.JobReleaseDay(p);  
      if (VERBOSE)
          cout << "Job " << in.JobId(p) << " has been delayed for " << start_day[p] - in.JobReleaseDay(p) << " days" << endl;
    }  
  }
  return cost;
}

int SP_Output::OpenRig() const
{
  int cost = 0;
  for (int t = 0; t < in.Rigs(); t++)
    for (int d = 0; d < in.Days(); d++)
       if (rig_day_job_list[t][d].size() > 0)
       {
          cost++;
          if (VERBOSE)
            cout << "Rig " << in.RigId(t) << " is open on day " << d << endl;
       }
  return cost;
}

int SP_Output::BayCapacity() const
{
  int cost = 0;
  for (int r = 0; r < in.Bays(); r++)
    for (int d = 0; d < in.Days(); d++)
       if (bay_day_job_list[r][d].size() > static_cast<unsigned>(in.BayCapacity(r)))
       {
          cost += bay_day_job_list[r][d].size() - in.BayCapacity(r);
          if (VERBOSE)
            cout << "Bay " << in.BayId(r) << " is overloaded by " << bay_day_job_list[r][d].size() - in.BayCapacity(r) << " on day " << d << endl;
         }
  return cost;
}

int SP_Output::BayKindMix() const
{
  int cost = 0;
  int r, d;
  for (r = 0; r < in.Bays(); r++)
    for (d = 0; d < in.Days(); d++)
    {
      cost += min(bay_day_a_jobs[r][d], bay_day_b_jobs[r][d]);
      if (VERBOSE)
        if (bay_day_a_jobs[r][d] > 0 && bay_day_b_jobs[r][d] > 0)
          cout << "Bay " << in.BayId(r) << " is kind-mixed " << bay_day_a_jobs[r][d] << "/" << bay_day_b_jobs[r][d] << " on day " << d << endl;
    }
  return cost;
}

int SP_Output::JobBayCompatibility() const
{
  int cost = 0;
  for (int p = 0; p < in.Jobs(); p++)
    if (bay[p] != -1 && in.IncompatibleBay(p,bay[p]))
    {
      cost++;
      if (VERBOSE)
        cout << "Bay " << in.BayId(bay[p]) << " is incompatible with job " << in.JobId(p) << endl;
    }
  return cost;
} 

int SP_Output::BayGradeMix() const
{ // computes max grade difference between jobs in the bay in the day
  int cost = 0;
  int r, d, g, p, min, max;
  unsigned i;
  for (r = 0; r < in.Bays(); r++)
	  for (d = 0; d < in.Days(); d++)
	  {
		  if (bay_day_job_list[r][d].size() > 0)
		  {
        p = bay_day_job_list[r][d][0];
			  if(p<in.Jobs())
          min = in.JobGrade(bay_day_job_list[r][d][0]);
        else
          min = in.HoldoverGrade(bay_day_job_list[r][d][0]-in.Jobs());
			  max = min;
		    for (i = 1; i < bay_day_job_list[r][d].size(); i++)
			  {
          p = bay_day_job_list[r][d][i];
          if(p<in.Jobs())
			      g = in.JobGrade(bay_day_job_list[r][d][i]);
          else
            g = in.HoldoverGrade(bay_day_job_list[r][d][i]-in.Jobs());
			    if (g < min)
				    min = g;
			    else if (g > max)
				    max = g;
			    }
			  if (max > min)
        {
          cost += max - min;
          if (VERBOSE)
             cout << "Bay " << in.BayId(r) << " is grade-mixed " << min << "/" << max << " on day " << d << endl;
        }
		}
	}
  return cost;
}

int SP_Output::BayLevel() const
{
  int cost = 0;
  int r, s, s1, n, d, p;
  unsigned i;
  for (r = 0; r < in.Bays(); r++)
    for (s = 0; s < in.Shifts(); s++)
    {
      d = s / in.ShiftsPerDay();
      n = bay_shift_worker[r][s]; // worker assigned to the bay in that shift
      for (i = 0; i < bay_day_job_list[r][d].size(); i++)
      {
        p = bay_day_job_list[r][d][i];
        if(p<in.Jobs()){
          s1 = s - start_day[p] * in.ShiftsPerDay(); // translation of the shift w.r.t. the start of the job
          if (in.JobLevelRequired(p,s1) > in.WorkerLevel(n))
          {
            cost += in.JobLevelRequired(p,s1) - in.WorkerLevel(n);
            if (VERBOSE)
              cout << "Worker " << in.WorkerId(n) << " is underqualified for job " << 
              in.JobId(p) << " in bay " << in.BayId(r) << " in shift " << in.ShiftDescription(s) << endl;
          }
        }
        else if (in.HoldoverLevelRequired(p-in.Jobs(),s) > in.WorkerLevel(n))
          {
            cost += in.HoldoverLevelRequired(p-in.Jobs(),s) - in.WorkerLevel(n);
            if (VERBOSE)
              cout << "Worker " << in.WorkerId(n) << " is underqualified for holdover " << 
              in.HoldoverId(p-in.Jobs()) << " in bay " << in.BayId(r) << " in shift " << in.ShiftDescription(s) << endl;
          }
        }
    }
  return cost;
}

int SP_Output::StartDay() const
{
  int cost = 0;
  for (int p = 0; p < in.Jobs(); p++)
    if (start_day[p] != -1 && 
        (start_day[p] < in.JobReleaseDay(p)
         || (start_day[p] > in.JobLastPossibleDay(p))))
    {
      cost++;
      if (VERBOSE)
      {
        if (start_day[p] < in.JobReleaseDay(p))
          cout << "Job " << in.JobId(p) << " is started at " 
               << start_day[p] << " before the release date " << in.JobReleaseDay(p) << endl;
        else
           cout << "Job " << in.JobId(p) << " is started at " 
               << start_day[p] << " after the last possible date " << in.JobLastPossibleDay(p) << endl;
      }
   }
  return cost;
}

int SP_Output::WorkerPresence() const
{
  int cost = 0;
  int r, s, n;
  for (r = 0; r < in.Bays(); r++)
    for (s = 0; s < in.Shifts(); s++)
    {
      n = bay_shift_worker[r][s]; 
      if (n != -1 && !in.IsWorkerWorkingInShift(n,s))
      {
        cost++;
        if (VERBOSE)
             cout << "Worker " << in.WorkerId(n) << " assigned in a non-working shift: " << s/in.ShiftsPerDay() << "@" << in.ShiftName(s%in.ShiftsPerDay()) << endl;
      }
    }
  return cost;
}

int SP_Output::UncoveredBay() const
{
  int cost = 0;
  int r, s;
  for (r = 0; r < in.Bays(); r++)
    for (s = 0; s < in.Shifts(); s++)
      if (bay_shift_worker[r][s] == -1 && bay_day_job_list[r][s/in.ShiftsPerDay()].size()>0) 
      {
        cost++;
        if (VERBOSE)
             cout << "Bay " << in.BayId(r) << " is uncovered in shift "  << in.ShiftDescription(s) <<endl;
      }
  return cost;
}

int SP_Output::ExcessiveWorkerEffort() const
{
  int cost = 0;
  int n, r, s, s1, d, p, load, k;
  unsigned i, j;
  for (n = 0; n < in.Workers(); n++)
    for (k = 0; k < in.WorkerWorkingShifts(n); k++)
    {
      s = in.WorkerWorkingShift(n,k);
      d = s / in.ShiftsPerDay();
      load = 0;
      for (i = 0; i < worker_shift_bay_list[n][s].size(); i++)
      {
        r = worker_shift_bay_list[n][s][i];
        for (j = 0; j < bay_day_job_list[r][d].size(); j++)
        {
          p = bay_day_job_list[r][d][j];
          if(p<in.Jobs()){
            s1 = s - start_day[p] * in.ShiftsPerDay(); 
            load += in.JobEffortRequired(p,s1);
          }
          else
            load += in.HoldoverEffortRequired(p-in.Jobs(),s);
        }
      }
      if (load > in.WorkerMaxLoad(n,s))
      {
        cost += load - in.WorkerMaxLoad(n,s);
        if (VERBOSE)
          cout << "Excessive effort  " << load - in.WorkerMaxLoad(n,s) << " for worker " <<
          in.WorkerId(n) << " in shift " << in.ShiftDescription(s) << endl;

      }
    }
  return cost;
}

int SP_Output::WorkerContinuity() const
{ // number of distinct workers per job
  int cost = 0, count;
  for (int o = 0; o < in.Holdovers(); o++)
  {
    count = CountHoldoverWorkers(o);
      if (count > 0)
      {
        cost += count;
        if (VERBOSE)
          cout << count << " distinct workers for holdover " << in.HoldoverId(o) << endl; 
      }
  }
  for (int p = 0; p < in.Jobs(); p++)
  {
    if (start_day[p] != -1)
    {
      count = CountDistinctWorkers(p);
      if (count > 0)
      {
        cost += count;
        if (VERBOSE)
          cout << count << " distinct workers for job " << in.JobId(p) << endl; 
      }
    }
  }
  return cost;
}

int SP_Output::CountDistinctWorkers(int p) const
{
	int count = 0, n, s, st = job_shift_worker[p].size();
	vector<bool> tag(in.Workers(), false);
	for (s = 0; s < min(st,(in.Days()-start_day[p])*in.ShiftsPerDay()); s++)
	{
		n = job_shift_worker[p][s];
		if (n != -1 && !tag[n])
		{
			tag[n] = true;
			count++;
		}
	}
	return count;
}

int SP_Output::CountHoldoverWorkers(int o) const
{
  int count = 0, n, s;
	vector<bool> tag(in.Workers(), false);
	for (s = 0; s < in.HoldoverDaysInBay(o)*in.ShiftsPerDay(); s++)
	{
		n = job_shift_worker[o+in.Jobs()][s];
		if (n != -1 && !tag[n])
		{
			tag[n] = true;
			count++;
		}
	}
  return count;
}


void SP_Output::PrintCosts() const
{
  int total_violations = 0, total_cost = 0;
  unsigned i;

  vector<pair<string,int>> violations{
	  {"BayKindMix", BayKindMix()},
	  {"JobBayCompatibility", JobBayCompatibility()},
	  {"InspectorOvertime", InspectorOvertime()},
	  {"RigOvertime", RigOvertime()},
	  {"MandatoryUnscheduledJobs", MandatoryUnscheduledJobs()},
	  {"StartDay", StartDay()},
	  {"BayCapacity", BayCapacity()},
	  {"WorkerPresence", WorkerPresence()},
	  {"UncoveredBay", UncoveredBay()}};

  vector<pair<string,int>> costs{
	  {"BayGradeMix", BayGradeMix()},
	  {"BayLevel", BayLevel()},
	  {"WorkerContinuity", WorkerContinuity()},
	  {"ExcessiveWorkerEffort", ExcessiveWorkerEffort()},
	  {"OpenRig", OpenRig()},
    {"InspectorTransfer", InspectorTransfer()},
	  {"JobDelay", JobDelay()},
	  {"OptionalUnscheduledJobs", OptionalUnscheduledJobs()}};
   

  cout << "VIOLATIONS: " << endl;
  for (i = 0; i < violations.size(); i++)
  {
      cout.setf(ios::left, ios::adjustfield);      
      cout << setfill('.') << setw(30) << violations[i].first; 
      cout.setf(ios::right, ios::adjustfield);      
      cout << setfill('.') << setw(5) << violations[i].second << endl;
	    total_violations += violations[i].second;
  }
  cout << "Total violations = " << total_violations << endl;

  cout << endl;
  cout << "COSTS (weight X cost): " << endl;
  for (i = 0; i < costs.size(); i++)
  {
    cout.setf(ios::left, ios::adjustfield);      
    cout << setfill('.') << setw(30) << costs[i].first;
    cout.setf(ios::right, ios::adjustfield);      
    cout << setfill('.') << setw(10) << costs[i].second * in.Weight(i);
	  cout << " (" << setfill(' ') << setw(3) << in.Weight(i) << " X " << setw(3) << costs[i].second << ")" << endl; 
    total_cost += costs[i].second * in.Weight(i);
  }
  cout << "Total cost = " << total_cost << endl;
}

int main(int argc, const char *argv[])
{
  if (argc != 3 && argc != 4)
  {
    cerr << "Usage: " << argv[0] << " <instance_file> <solution_file> [verbose]" << endl;
    exit(1);
  }
  string instance_file_name = argv[1];
  string solution_file_name = argv[2];
  bool verbose = (argc == 4); // any word passed as fourth argument is interpreted as "verbose"

  SP_Input in(instance_file_name);
  SP_Output out(in, solution_file_name, verbose); 
  out.PrintCosts();
  return 0;
}
