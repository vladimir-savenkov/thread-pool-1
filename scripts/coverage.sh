#!/usr/bin/env bash
# Покрытие src/ и include/, с объединением заголовков из разных объектов.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build="$root/build/debug/coverage"
report="$build/coverage-report"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER="${CXX:-g++}" -DTHREAD_POOL_WERROR=ON -DENABLE_COVERAGE=ON
cmake --build "$build" --parallel "${BUILD_JOBS:-2}"
# Повторный запуск измеряет только текущий прогон тестов.
find "$build" -name '*.gcda' -delete
ctest --test-dir "$build" --output-on-failure

python3 - "$root" "$build" "$report" "${GCOV:-gcov}" <<'PY'
import pathlib
import shutil
import subprocess
import sys

root, build, report = (pathlib.Path(arg).resolve() for arg in sys.argv[1:4])
gcov = sys.argv[4]
if report.exists():
    shutil.rmtree(report)
report.mkdir(parents=True)
objects = sorted(build.rglob("*.gcno"))
if not objects:
    raise SystemExit("Нет файлов .gcno: проверьте инструментацию покрытия.")
for obj in objects:
    output = report / "obj" / obj.relative_to(build).parent
    output.mkdir(parents=True, exist_ok=True)
    result = subprocess.run([gcov, "-p", str(obj)], cwd=output,
                            capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(result.stdout + result.stderr)

# Каждый номер строки учитывается один раз, даже для шаблонов в заголовке.
files = {}
for gcov_file in report.rglob("*.gcov"):
    lines = gcov_file.read_text(encoding="utf-8", errors="replace").splitlines()
    source = None
    for line in lines:
        parts = line.split(":", 2)
        if len(parts) == 3 and parts[1].strip() == "0":
            field = parts[2].strip()
            if field.startswith("Source:"):
                source = pathlib.Path(field[len("Source:"):].strip())
                break
    if source is None:
        continue
    if not source.is_absolute():
        source = root / source
    source = source.resolve()
    if not (source.is_relative_to(root / "src") or source.is_relative_to(root / "include")):
        continue
    counts = files.setdefault(str(source.relative_to(root)), {})
    for line in lines:
        parts = line.split(":", 2)
        if len(parts) != 3:
            continue
        hits, number = (part.strip() for part in parts[:2])
        if not number.isdigit() or int(number) == 0 or hits == "-":
            continue
        hits = hits.rstrip("*")
        counts[int(number)] = counts.get(int(number), 0) + (int(hits) if hits.isdigit() else 0)

if not files or not any(files.values()):
    raise SystemExit("gcov не нашёл исполняемых строк проекта; отчёт не создан.")

def percentage(covered, total):
    return f"{100 * covered / total:.2f}%" if total else "n/a"

rows = [(name, len(counts), sum(hits > 0 for hits in counts.values()))
        for name, counts in sorted(files.items())]
rows.append(("TOTAL", sum(row[1] for row in rows), sum(row[2] for row in rows)))
text = [f"{'Lines':>7}  {'Covered':>7}  {'Percent':>8}  File"]
markdown = ["# Покрытие кода", "", "| Файл | Строк | Покрыто | Покрытие |",
            "|---|---:|---:|---:|"]
for name, total, covered in rows:
    percent = percentage(covered, total)
    text.append(f"{total:>7}  {covered:>7}  {percent:>8}  {name}")
    markdown.append(f"| `{name}` | {total} | {covered} | {percent} |")
text_report = "\n".join(text) + "\n"
(report / "coverage.txt").write_text(text_report, encoding="utf-8")
(report / "coverage.md").write_text("\n".join(markdown) + "\n", encoding="utf-8")
print(text_report, end="")
print(f"Отчёты: {report}")
PY
