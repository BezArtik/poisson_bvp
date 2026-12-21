#!/usr/bin/env python3
"""
Собирает C++ проект poisson_bvp, запускает приложение на конфиге,
сохраняет stderr-вывод и выводит все необходимые таблицы прямо в stdout.
"""

import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD_DIR = ROOT / "out" / "build" / "clang-release"
APP = BUILD_DIR / "poisson_app"

OUTPUT_DIR = ROOT / "labwork" / "output"
PY = sys.executable


def run(cmd: list, verbose: bool, capture_stderr: bool = False, capture_stdout: bool = False) -> tuple[str, str]:
    """Запускает команду. Возвращает (stdout, stderr)."""
    if verbose:
        print("  $", " ".join(str(c) for c in cmd))

    # Если нужно захватить вывод, всегда capture_output=True
    need_capture = capture_stderr or capture_stdout or not verbose

    if need_capture:
        result = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True)
    else:
        result = subprocess.run(cmd, cwd=ROOT, text=True)

    if result.returncode != 0:
        if result.stdout:
            sys.stderr.write(result.stdout)
        if result.stderr:
            sys.stderr.write(result.stderr)
        sys.exit(f"error: command failed with code {result.returncode}")

    return result.stdout or "", result.stderr or ""


def main() -> None:
    parser = argparse.ArgumentParser(description="Build & run poisson_bvp, print tables.")
    parser.add_argument("--config", default="config.toml",
                        help="Path to TOML config (default: config.toml in project root)")
    parser.add_argument("-v", "--verbose", action="store_true", help="Show full output")
    args = parser.parse_args()
    verbose = args.verbose

    config_path = ROOT / args.config
    if not config_path.is_file():
        sys.exit(f"error: config file not found: {config_path}\n"
                 f"       Create it or pass a different path with --config <path>")

    # ---- 1. Проверка сборки ----
    if not APP.is_file():
        sys.exit(f"error: {APP} not found. Build first:\n"
                 f"  cmake --preset clang-release\n"
                 f"  cmake --build --preset clang-release")

    # ---- 2. Build (инкрементально) ----
    print("==> building")
    run(["cmake", "--build", "--preset", "clang-release"], verbose)

    # ---- 3. Подготовка директории для CSV ----
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)

    # ---- 4. Запуск приложения, перехват stderr ----
    print("==> running app")
    _, stderr = run([str(APP), str(config_path)], verbose, capture_stderr=True)

    summary_path = OUTPUT_DIR / "summary.txt"
    summary_path.write_text(stderr)
    
    print("\n--- Summary (saved to labwork/output/summary.txt) ---")
    for line in stderr.strip().splitlines():
        print(f"  {line}")
    print("-----------------------------------------------------\n")

    # ---- 5. Проверка, что CSV сгенерировались ----
    expected_csvs = [
        OUTPUT_DIR / "iter_1.csv",
        OUTPUT_DIR / "iter_2.csv",
        OUTPUT_DIR / "final.csv",
    ]
    for csv in expected_csvs:
        if not csv.is_file():
            sys.exit(f"error: expected CSV not found: {csv}")

    # ---- 6. Таблицы для отчёта прямо в консоль ----
    # Формат: (Заголовок, Имя CSV, Колонка)
    tables = [
        ("Таблица 1: Точное решение u(x_i, y_j)", "final.csv",  "u"),
        ("Таблица 4: 1-я итерация (программа)",   "iter_1.csv", "v"),
        ("Таблица 6: 2-я итерация (программа)",   "iter_2.csv", "v"),
        ("Таблица 7: Финальное решение",          "final.csv",  "v"),
    ]

    for title, csv_name, col in tables:
        print(f"=== {title} ===")
        csv_path = OUTPUT_DIR / csv_name
        stdout, _ = run(
            [PY, "tools/make_grid_table.py", str(csv_path), "--col", col],
            verbose, capture_stdout=True,
        )
        print(stdout)
        print() # Пустая строка между таблицами

    print("==> done")


if __name__ == "__main__":
    main()
