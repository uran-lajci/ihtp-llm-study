DRAFT (not yet piloted)

You are comparing published solution methods for the Integrated Healthcare Timetabling Problem (IHTP) of the IHTC-2024 competition with 30 solvers that an AI coding agent wrote without internet access, one per public instance. Your task is to find which published ingredients the agent used, which it did not, and which of its ingredients are not in the published work, accurately and only from the evidence in the files.

Workspace (current directory):
- `literature/<key>/`: for each paper, `paper.csv` (bibliographic data and type), `method.csv` (the coded method, for method papers) and `notes.md`, written by an earlier analysis with the codebook. `literature/<key>/paper.txt` is the paper's text.
- `llm/families.md`, `llm/families.csv`, `llm/development.md`: the earlier comparison of the 30 agent-written solvers. `llm/version_features.csv`: the coding of every version. `llm/solvers/iNN.cpp`: the 30 final solvers.
- `codebook.md`: the codes used.
- `output/`: write your results here.

Write in `output/`:
1. `inclusion.csv` with columns `key`, `included`, `reason`: which papers enter the comparison (type `solution_method` or `bounds`) and why the others do not.
2. `ingredients.csv` with columns `field`, `code`, `papers`, `n_papers`, `n_llm_final`, `n_llm_any_version`: for every codebook field and code that occurs in at least one paper or one solver, the papers that use it (keys separated by `;`), and how many of the 30 final solvers, and of the 30 sessions in any version, use it.
3. `distinctive.csv` with columns `key`, `feature`, `found_in`, `evidence`: for each distinctive feature listed in the papers' `method.csv`, whether it appears in any agent-written solver (`found_in`: instances separated by `;`, or empty), with the code location or the reason it does not match.
4. `comparison.md`: at most two pages. What the published methods have in common and how they differ; which published ingredients the agent used, which it never used, which agent ingredients have no published counterpart; and whether any solver reproduces a design specific to one paper closely enough to suggest recall from training data, with the evidence.

Rules: base every statement on the files; a generic technique (for example simulated annealing with a swap move) is not evidence of recall, only specific combinations or parameter values are. You have {MINUTES} minutes; the session is stopped at {END_TIME} without warning. Write `output/` early and refine it.
