#define _CRT_SECURE_NO_WARNINGS
#include <locale.h>
#include <stdio.h>
#include <math.h>
#define N_VALUES 5
#define K_DERIV  2
#define L_THRESHOLD 1.0
int compute_and_check(const char* name);
int main(void)
{
    setlocale(LC_ALL, "Russian");

    printf("Программа контроля облачной инфраструктуры (этап 1).\n");
    printf("Для каждого компонента введите %d значений X[1..%d].\n", N_VALUES, N_VALUES);
    int a = compute_and_check("APP");
    int b = compute_and_check("SSD");
    int c = compute_and_check("LOG");

    printf("\nПроверка инцидента (Два из трёх):\n");
    if ((a && b) || (a && c) || (b && c))
        printf("Инцидент зафиксирован!\n");
    else
        printf("Инцидентов не обнаружено. Все системы в норме.\n");

    return 0;
}
int compute_and_check(const char* name)
{
    double x[N_VALUES];
    int run = 0;
    int warn = 0;
    printf("\n%s:\n", name);
    for (int i = 0; i < N_VALUES; i++) {
        printf("  X[%d] = ", i + 1);
        if (scanf("%lf", &x[i]) != 1) {
            printf("  Ошибка ввода.\n");
            return 0;
        }
    }
    for (int i = K_DERIV; i < N_VALUES; i++) {
        double q;
        if (x[i - K_DERIV] == 0.0) {
            printf("  Q[%d] = ОШИБКА (X[%d] = 0)\n", i + 1, i - K_DERIV + 1);
            run = 0;
            continue;
        }
        double d = (x[i] - x[i - K_DERIV]) / x[i - K_DERIV];
        q = d * d;

        if (fabs(q) > L_THRESHOLD) {
            run++;
            if (run >= 2) {
                warn = 1;
                printf("  Q[%d] = %.6f  ПРЕДУПРЕЖДЕНИЕ\n", i + 1, q);
            }
            else {
                printf("  Q[%d] = %.6f  норма (серия 1)\n", i + 1, q);
            }
        }
        else {
            run = 0;
            printf("  Q[%d] = %.6f  НОРМА\n", i + 1, q);
        }
    }
    printf("  Состояние: %s\n", warn ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");
    return warn;
}

