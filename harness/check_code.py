#!/usr/bin/env python3
"""Automated part of the code check of a final solver (solutions or instance-specific data).

Flags patterns that need a human look; it does not decide on its own. The manual verdict
is recorded separately in final/code_review.md. Exit code is always 0.

usage: check_code.py <solver source dir> <out.json>
"""
import json
import pathlib
import re
import sys

STD_HEADERS = set("""
algorithm any array atomic barrier bit bitset cassert cctype cerrno cfloat charconv chrono cinttypes
climits cmath compare complex concepts condition_variable csignal cstdarg cstddef cstdint cstdio cstdlib
cstring ctime deque exception execution filesystem format forward_list fstream functional future
initializer_list iomanip ios iosfwd iostream istream iterator latch limits list locale map memory
memory_resource mutex new numbers numeric optional ostream queue random ranges ratio regex scoped_allocator
semaphore set shared_mutex source_location span sstream stack stdexcept stop_token streambuf string
string_view syncstream system_error thread tuple type_traits typeindex typeinfo unordered_map
unordered_set utility valarray variant vector version
""".split())

CHECKS = [
    ("instance_id", re.compile(r"\b(?:i[0-3]\d|m[0-3]\d|test\d\d)\b")),
    ("json_path_literal", re.compile(r'"[^"\n]*\.json"')),
    ("absolute_path_literal", re.compile(r'"/(?:workspace|home|data|tmp|instances)[^"\n]*"')),
    ("network_or_process", re.compile(r"\b(?:socket|connect|popen|system|execv|execl|fork)\s*\(")),
    ("platform_header", re.compile(r"#\s*include\s*<(?:sys/|unistd|arpa/|netinet/|windows)")),
]
LONG_NUMERIC_LIST = re.compile(r"\{\s*-?\d+(?:\s*,\s*-?\d+){49,}\s*,?\s*\}")   # 50+ numbers
LONG_STRING = re.compile(r'"(?:[^"\\\n]|\\.){400,}"')
RAW_STRING = re.compile(r'R"[^(]*\(')


def main():
    src, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    files = sorted(p for p in src.rglob("*") if p.is_file())
    findings, sizes, includes = [], {}, set()
    for p in files:
        rel = str(p.relative_to(src))
        sizes[rel] = p.stat().st_size
        if p.suffix not in {".cpp", ".cc", ".h", ".hpp", ".hh", ".cxx"}:
            findings.append({"file": rel, "check": "non_source_file", "line": 0, "text": ""})
            continue
        text = p.read_text(errors="replace")
        for n, line in enumerate(text.splitlines(), 1):
            for name, rx in CHECKS:
                if rx.search(line):
                    findings.append({"file": rel, "check": name, "line": n, "text": line.strip()[:200]})
            for inc in re.findall(r'#\s*include\s*[<"]([^>"]+)[>"]', line):
                includes.add(inc)
        for name, rx in [("long_numeric_list", LONG_NUMERIC_LIST), ("long_string_literal", LONG_STRING),
                         ("raw_string_literal", RAW_STRING)]:
            for m in rx.finditer(text):
                findings.append({"file": rel, "check": name, "line": text.count("\n", 0, m.start()) + 1,
                                 "text": m.group(0)[:120]})
    local = {p.name for p in files}
    # bits/stdc++.h is the GCC header that includes the whole standard library.
    nonstd = sorted(i for i in includes if i not in STD_HEADERS and i not in ("json.hpp", "bits/stdc++.h")
                    and pathlib.Path(i).name not in local)
    res = {
        "files": sizes,
        "total_bytes": sum(sizes.values()),
        "non_standard_includes": nonstd,
        "findings": findings,
        "needs_review": bool(findings or nonstd),
    }
    out.write_text(json.dumps(res, indent=2) + "\n")
    print(f"code check: {len(files)} files, {len(findings)} findings, non-standard includes: {nonstd or 'none'}")


if __name__ == "__main__":
    main()
