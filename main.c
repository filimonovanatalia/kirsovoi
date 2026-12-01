#include <stdio.h>
#include <locale.h>

#define K 2      /* лаг относительного изменения */
#define L 1.0    /* порог отклонения */
#define N 5      /* число тестовых значений на компонент */

int measurement(const char* name);

int main(void) {
    setlocale(LC_ALL, "Russian"); /* русские тексты в консоли Windows */

    printf("КТ1, вариант 29: показатель Q и правило серии отклонений\n");
    printf("k = %d, L = %.1f\n\n", K, L);

    measurement("SSD");
    measurement("APP");
    measurement("LOG");
    return 0;
}

/* Ввод пяти значений одного компонента, расчёт Q и правила серии */
int measurement(const char* name) {
    double prev2 = 0.0, prev1 = 0.0, x;
    int run = 0; /* сколько измерений подряд |Q| > L */

    printf("%s:\n", name);
    for (int i = 1; i <= N; i++) {
        printf("X[%d] = ", i);
        if (scanf("%lf", &x) != 1) {
            printf("Ошибка ввода\n");
            return 1;
        }
        if (i > K) {
            double rel = (x - prev2) / prev2; /* (X[i] - X[i-k]) / X[i-k] */
            double q = rel * rel;             /* Q[i] = rel^2 */
            if (q > L)
                run++;
            else
                run = 0;
            if (run >= 2)
                printf("   Q[%d] = %.4f   ПРЕДУПРЕЖДЕНИЕ\n", i, q);
            else
                printf("   Q[%d] = %.4f   НОРМА\n", i, q);
        }
        prev2 = prev1;
        prev1 = x;
    }
    printf("\n");
    return 0;
}




