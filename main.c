#define _CRT_SECURE_NO_WARNINGS
#include <locale.h>
#include <stdio.h>
#include <math.h>

#define L_THRESHOLD 1.0

double read_value(int index);
double calc_q(double current, double previous);
int check_state(double q, int* run);

int main(void)
{
    setlocale(LC_ALL, "Russian");

    printf("Программа контроля облачной инфраструктуры.\n");
    printf("Рассчитывает производные показатели и определяет состояние компонентов.\n\n");

    int a, b, c;
    int run;
    double x1, x2, x3, x4, x5;
    double q3, q4, q5;
    int warn;
    int i;

    /* --- Компонент APP --- */
    printf("APP:\n");
    x1 = read_value(1);
    x2 = read_value(2);
    x3 = read_value(3);
    x4 = read_value(4);
    x5 = read_value(5);

    q3 = calc_q(x3, x1);
    q4 = calc_q(x4, x2);
    q5 = calc_q(x5, x3);

    run = 0; warn = 0;
    if (check_state(q3, &run)) { warn = 1; printf("  Q[3] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q3); }
    else { printf("  Q[3] = %.6f  НОРМА\n", q3); }

    if (check_state(q4, &run)) { warn = 1; printf("  Q[4] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q4); }
    else { printf("  Q[4] = %.6f  НОРМА\n", q4); }

    if (check_state(q5, &run)) { warn = 1; printf("  Q[5] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q5); }
    else { printf("  Q[5] = %.6f  НОРМА\n", q5); }

    a = warn;
    printf("  Состояние: %s\n\n", warn ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

    /* --- Компонент SSD --- */
    printf("SSD:\n");
    x1 = read_value(1);
    x2 = read_value(2);
    x3 = read_value(3);
    x4 = read_value(4);
    x5 = read_value(5);

    q3 = calc_q(x3, x1);
    q4 = calc_q(x4, x2);
    q5 = calc_q(x5, x3);

    run = 0; warn = 0;
    if (check_state(q3, &run)) { warn = 1; printf("  Q[3] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q3); }
    else { printf("  Q[3] = %.6f  НОРМА\n", q3); }

    if (check_state(q4, &run)) { warn = 1; printf("  Q[4] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q4); }
    else { printf("  Q[4] = %.6f  НОРМА\n", q4); }

    if (check_state(q5, &run)) { warn = 1; printf("  Q[5] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q5); }
    else { printf("  Q[5] = %.6f  НОРМА\n", q5); }

    b = warn;
    printf("  Состояние: %s\n\n", warn ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

    /* --- Компонент LOG --- */
    printf("LOG:\n");
    x1 = read_value(1);
    x2 = read_value(2);
    x3 = read_value(3);
    x4 = read_value(4);
    x5 = read_value(5);

    q3 = calc_q(x3, x1);
    q4 = calc_q(x4, x2);
    q5 = calc_q(x5, x3);

    run = 0; warn = 0;
    if (check_state(q3, &run)) { warn = 1; printf("  Q[3] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q3); }
    else { printf("  Q[3] = %.6f  НОРМА\n", q3); }

    if (check_state(q4, &run)) { warn = 1; printf("  Q[4] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q4); }
    else { printf("  Q[4] = %.6f  НОРМА\n", q4); }

    if (check_state(q5, &run)) { warn = 1; printf("  Q[5] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", q5); }
    else { printf("  Q[5] = %.6f  НОРМА\n", q5); }

    c = warn;
    printf("  Состояние: %s\n\n", warn ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

    /* --- Проверка инцидента (Два из трёх) --- */
    printf("Проверка инцидента (Два из трёх):\n");
    if ((a && b) || (a && c) || (b && c))
        printf("Инцидент зафиксирован!\n");
    else
        printf("Инцидентов не обнаружено. Все системы в норме.\n");

    return 0;
}

double read_value(int index)
{
    double val;
    printf("  X[%d] = ", index);
    if (scanf("%lf", &val) != 1) {
        printf("  Ошибка ввода!\n");
        return 0.0;
    }
    return val;
}

double calc_q(double current, double previous)
{
    double d;
    if (previous == 0.0) {
        return NAN; /* Защита от деления на ноль */
    }
    d = (current - previous) / previous;
    return d * d;
}

int check_state(double q, int* run)
{
    if (isnan(q)) {
        *run = 0;
        return 0;
    }
    if (fabs(q) > L_THRESHOLD) {
        (*run)++;
        if (*run >= 2) return 1;
    }
    else {
        *run = 0;
    }
    return 0;
}

