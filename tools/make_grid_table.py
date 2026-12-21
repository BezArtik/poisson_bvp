#!/usr/bin/env python3
import argparse
import pandas as pd
import numpy as np
from pathlib import Path

def main():
    parser = argparse.ArgumentParser(description="Generate 2D grid table from CSV.")
    parser.add_argument("csv", type=Path, help="Path to the CSV file")
    parser.add_argument("--col", type=str, default="v", choices=["v", "u", "error"], 
                        help="Which column to output (v, u, or error)")
    args = parser.parse_args()

    df = pd.read_csv(args.csv)
    
    # Получаем уникальные значения x и y, сортируем их
    xs = sorted(df["x"].unique())
    ys = sorted(df["y"].unique(), reverse=True) # Чтобы y3 был сверху, а y0 снизу
    
    # Создаем пустую матрицу
    matrix = np.zeros((len(ys), len(xs)))

    for _, row in df.iterrows():
        i = xs.index(row["x"])
        j = ys.index(row["y"])
        matrix[j][i] = row[args.col]

    # Вывод в консоль
    print(f"\n--- Table for column '{args.col}' from {args.csv.name} ---")
    
    # Форматируем заголовок
    header = "        " + "".join([f"x_{i:<7}" for i in range(len(xs))])
    print(header)
    
    # Выводим строки
    for j_idx, y_val in enumerate(ys):
        # Округляем до 3 знаков, как требуется в бланке
        row_str = "".join([f"{matrix[j_idx][i]:<9.5f}" for i in range(len(xs))])
        print(f"y_{len(ys)-1-j_idx:<2} |  {row_str}")

if __name__ == "__main__":
    main()
