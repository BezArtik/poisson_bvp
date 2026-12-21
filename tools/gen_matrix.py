#!/usr/bin/env python3
import numpy as np

def main():
    a, b = 0.0, 2.0
    c, d = 0.0, 1.0
    n, m = 3, 3

    h = (b - a) / n
    k = (d - c) / m

    h2 = h * h
    k2 = k * k

    # Коэффициенты
    A_diag = -2 * (1/h2 + 1/k2)
    A_x = 1/h2
    A_y = 1/k2

    print(f"h = {h}, k = {k}")
    print(f"1/h^2 = {A_x}, 1/k^2 = {A_y}")
    print(f"Диагональный элемент A = {A_diag}\n")

    # Матрица A (4x4) для узлов (1,1), (2,1), (1,2), (2,2)
    A = np.zeros((4, 4))
    
    # Узел (1,1)
    A[0, 0] = A_diag
    A[0, 1] = A_x  # (2,1)
    A[0, 2] = A_y  # (1,2)
    
    # Узел (2,1)
    A[1, 0] = A_x  # (1,1)
    A[1, 1] = A_diag
    A[1, 3] = A_y  # (2,2)
    
    # Узел (1,2)
    A[2, 0] = A_y  # (1,1)
    A[2, 2] = A_diag
    A[2, 3] = A_x  # (2,2)
    
    # Узел (2,2)
    A[3, 1] = A_y  # (2,1)
    A[3, 2] = A_x  # (1,2)
    A[3, 3] = A_diag

    print("Матрица A (LaTeX):")
    print(r"\begin{pmatrix}")
    for row in A:
        print(" & ".join([f"{val:g}" for val in row]) + r" \\")
    print(r"\end{pmatrix}")
    
    print("\nВектор F (LaTeX):")
    
    x1, x2 = 2/3, 4/3
    y1, y2 = 1/3, 2/3
    
    # Вычисляем значения на границах
    mu_l_1 = -(y1 - 0.5)**2
    mu_l_2 = -(y2 - 0.5)**2
    mu_r_1 = -(y1 - 0.5)**2
    mu_r_2 = -(y2 - 0.5)**2
    
    mu_b_1 = 0.75 - (x1 - 1)**2
    mu_b_2 = 0.75 - (x2 - 1)**2
    mu_t_1 = 0.75 - (x1 - 1)**2
    mu_t_2 = 0.75 - (x2 - 1)**2

    f_val = 4.0
    
    F = np.zeros(4)
    
    # Узел (1,1) - границы слева и снизу
    F[0] = -f_val - A_x * mu_l_1 - A_y * mu_b_1
    
    # Узел (2,1) - границы справа и снизу
    F[1] = -f_val - A_x * mu_r_1 - A_y * mu_b_2
    
    # Узел (1,2) - границы слева и сверху
    F[2] = -f_val - A_x * mu_l_2 - A_y * mu_t_1
    
    # Узел (2,2) - границы справа и сверху
    F[3] = -f_val - A_x * mu_r_2 - A_y * mu_t_2

    print(r"\begin{pmatrix}")
    for val in F:
        print(f"{val:g} " + r"\\")
    print(r"\end{pmatrix}")

if __name__ == "__main__":
    main()
