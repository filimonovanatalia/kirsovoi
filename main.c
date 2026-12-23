#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <locale.h>
#include <math.h>

#define N 5
#define K 2
#define L_THRESHOLD 1.0f
#define D_WINDOW 10

typedef struct {
    int   time;
    int   type;
    float value;
} Incident;

/* ---------- прототипы ---------- */
int   read_component(const char *name, float arr[], int n);
float calc_q(float x_curr, float x_prev);
int   check_state(float q_prev, float q_curr, float l);
int   is_incident(int st_ssd, int st_app, int st_log);

/* ---------- main ---------- */
int main(void) {
    float ssd[N], app[N], log_v[N];
    float q_ssd, q_app, q_log;
    float prev_q_ssd = 0.0f, prev_q_app = 0.0f, prev_q_log = 0.0f;
    int   state_ssd, state_app, state_log;
    Incident inc;
    int   i, t;

    setlocale(LC_ALL, "Russian");

    printf("Программа вычисляет производный показатель Q телеметрии,\n"
           "определяет состояние компонентов SSD/APP/LOG\n"
           "и проверяет инциденты по правилу \"два из трёх\".\n"
           "Вариант 29 | Параметры: k = %d; L = %.1f; D = %d; N = %d\n\n",
           K, L_THRESHOLD, D_WINDOW, N);

    if (!read_component("SSD", ssd, N))   return 1;
    if (!read_component("APP", app, N))   return 1;
    if (!read_component("LOG", log_v, N)) return 1;

    if (K >= N) {
        printf("Ошибка: шаг сравнения k=%d должен быть меньше N=%d.\n", K, N);
        return 1;
    }

    printf("\nРезультаты анализа:\n\n");

    for (i = K; i < N; i++) {
        t = i + 1;
        printf("--- Отсчёт %d (в паре с отсчётом %d) ---\n", t, t - K);

        /* SSD */
        q_ssd      = calc_q(ssd[i], ssd[i - K]);
        state_ssd  = check_state(prev_q_ssd, q_ssd, L_THRESHOLD);
        prev_q_ssd = q_ssd;
        printf("SSD: X[%d]=%g, X[%d]=%g -> Q = %.6f | %s\n",
               t, ssd[i], t - K, ssd[i - K], q_ssd,
               (state_ssd == 1) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

        /* APP */
        q_app      = calc_q(app[i], app[i - K]);
        state_app  = check_state(prev_q_app, q_app, L_THRESHOLD);
        prev_q_app = q_app;
        printf("APP: X[%d]=%g, X[%d]=%g -> Q = %.6f | %s\n",
               t, app[i], t - K, app[i - K], q_app,
               (state_app == 1) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

        /* LOG */
        q_log      = calc_q(log_v[i], log_v[i - K]);
        state_log  = check_state(prev_q_log, q_log, L_THRESHOLD);
        prev_q_log = q_log;
        printf("LOG: X[%d]=%g, X[%d]=%g -> Q = %.6f | %s\n",
               t, log_v[i], t - K, log_v[i - K], q_log,
               (state_log == 1) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

        /* инцидент */
        if (is_incident(state_ssd, state_app, state_log) && (t <= D_WINDOW)) {
            inc.time = t;
            inc.type = 1;
            inc.value = q_ssd;
            if (state_app == 1 && q_app > inc.value) inc.value = q_app;
            if (state_log == 1 && q_log > inc.value) inc.value = q_log;

            printf("-> ИНЦИДЕНТ! Время=%d, Тип=%d, Значение=%.6f\n",
                   inc.time, inc.type, inc.value);
        } else {
            printf("-> Инцидентов нет\n");
        }

        printf("\n");
    }

    return 0;
}

/* ---------- определения ---------- */

/*
 * Чтение n измерений компонента.
 * Возвращает 1 при успехе, 0 при ошибке ввода.
 */
int read_component(const char *name, float arr[], int n) {
    int i;
    printf("Введите %d отсчетов для компонента %s через пробел:\n", n, name);
    for (i = 0; i < n; i++) {
        if (scanf("%f", &arr[i]) != 1) {
            printf("Ошибка ввода данных для %s.\n", name);
            return 0;
        }
    }
    return 1;
}

/*
 * Q = ((x_curr - x_prev) / x_prev)^2.
 * При |x_prev| < 1e-6 возвращает 0.0f (защита от деления на ноль).
 */
float calc_q(float x_curr, float x_prev) {
    float diff;
    if (fabsf(x_prev) < 0.000001f) {
        return 0.0f;
    }
    diff = (x_curr - x_prev) / x_prev;
    return diff * diff;
}

/*
 * Правило «два подряд Q > L».
 * Q — квадрат, поэтому всегда >= 0; fabsf не нужен.
 * Возвращает 1 (ПРЕДУПРЕЖДЕНИЕ) или 0 (НОРМА).
 */
int check_state(float q_prev, float q_curr, float l) {
    if (q_prev > l && q_curr > l) {
        return 1;
    }
    return 0;
}

/*
 * Правило «два из трёх»: не менее двух компонентов в состоянии 1.
 * Возвращает 1 при инциденте, иначе 0.
 */
int is_incident(int st_ssd, int st_app, int st_log) {
    int cnt = (st_ssd != 0) + (st_app != 0) + (st_log != 0);
    return cnt >= 2;
}


