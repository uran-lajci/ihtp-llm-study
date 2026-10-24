You are coding a published paper on the Integrated Healthcare Timetabling Problem (IHTP) of the IHTC-2024 competition. Your task is to describe the paper and, if it proposes a method for solving IHTP instances, to code that method with a fixed codebook, accurately and only from the paper.

Workspace (current directory):
- `paper/paper.pdf`: the paper. `paper/paper.txt` is its text extracted with pdftotext (tables and formulas may be garbled there; check the PDF when in doubt).
- `problem/ihtp_description.txt` (and `.pdf`): the official problem description, for reference.
- `codebook.md`: the codes you must use.
- `output/`: write your results here.

The paper's key is `thesis_metaheuristics_es`. Write three files in `output/`, using exactly the columns and codes of `codebook.md`:

1. `paper.csv`: one row. `key` = `thesis_metaheuristics_es`. `title`, `authors` (surnames, separated by `;`), `year`, `venue` (journal, conference, thesis, preprint) as stated in the paper; `unknown` if not stated. `type` from the codebook. `team`: the competition team name if the paper says it took part in IHTC-2024, else empty. `competition_rank`: the final rank in IHTC-2024 if the paper states it, else empty. `code_available`: `yes` with the link if the paper links its code, else `no`. `results_reported`: which instances results are reported for (for example "i01-i30 and the 30 final instances", "none").

2. `method.csv`: for a paper of type `solution_method` or `bounds`, one row coding its main method (the one used for its reported results); otherwise only the header row. If the paper describes several methods, code the main one and list the others in `notes`. `distinctive_features`: the specific design elements that set this method apart (for example particular neighbourhoods, a particular decomposition, specific parameter values, a specific cost reformulation), concretely enough that they could be recognised in source code.

3. `notes.md`: at most one page. Summary of the method (construction, search, moves with how they are chosen, parameter values and how they were tuned, time use, threads, exact components), the main results and the authors' own conclusions on what mattered. Give page or section references.

Rules:
- Base every statement on the paper. If something is not stated, write `unknown` or say so; do not fill gaps from general knowledge.
- CSV: comma-separated with a header row; quote fields that contain commas, quotes or line breaks.
- You have 30 minutes; the session is stopped at 2026-10-24 18:03:39 CEST without warning. Write `output/` early and refine it.
