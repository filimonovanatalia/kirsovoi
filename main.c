#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <locale.h>
#include <math.h>

#define N 5

float calc_q(float x_curr, float x_prev);
int get_state(float q_prev, float q_curr, float l);
int is_incident(int st_ssd, int st_app, int st_log);

typedef struct {
    int time;
    int type;
    float value;
} Incident;

int main(void) {
    int k = 2;
    float L = 1.0f;
    int D = 10;
    int i, t;
    float q_ssd, q_app, q_log;
    float prev_q_ssd = 0.0f, prev_q_app = 0.0f, prev_q_log = 0.0f;
    int state_ssd, state_app, state_log;
    float ssd[N], app[N], log_v[N];
    Incident inc;

    setlocale(LC_ALL, "");

    printf("Программа анализа телеметрии облачной инфраструктуры.\n"
        "Назначение: ввод телеметрических измерений, расчет производных показателей Q,\n"
        "определение состояния компонентов и регистрация инцидентов.\n"
        "Вариант 29 (компоненты: SSD, APP, LOG)\n"
        "Параметры: k = %d; L = %.1f; D = %d\n\n", k, L, D);

    printf("Введите %d отсчетов для компонента SSD через пробел:\n", N);
    for (i = 0; i < N; i++) {
        if (scanf("%f", &ssd[i]) != 1) {
            printf("Ошибка ввода данных для SSD.\n");
            return 1;
        }
    }

    printf("Введите %d отсчетов для компонента APP через пробел:\n", N);
    for (i = 0; i < N; i++) {
        if (scanf("%f", &app[i]) != 1) {
            printf("Ошибка ввода данных для APP.\n");
            return 1;
        }
    }

    printf("Введите %d отсчетов для компонента LOG через пробел:\n", N);
    for (i = 0; i < N; i++) {
        if (scanf("%f", &log_v[i]) != 1) {
            printf("Ошибка ввода данных для LOG.\n");
            return 1;
        }
    }

    printf("\nРезультаты анализа:\n\n");

    for (i = k; i < N; i++) {
        t = i + 1;
        printf("--- Отсчет %d (в паре с отсчетом %d) ---\n", t, t - k);

        q_ssd = calc_q(ssd[i], ssd[i - k]);
        state_ssd = get_state(prev_q_ssd, q_ssd, L);
        prev_q_ssd = q_ssd;
        printf("SSD: X[%d]=%.1f, X[%d]=%.1f -> Q = %.6f | %s\n",
            t, ssd[i], t - k, ssd[i - k], q_ssd,
            (state_ssd == 1) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

        q_app = calc_q(app[i], app[i - k]);
        state_app = get_state(prev_q_app, q_app, L);
        prev_q_app = q_app;
        printf("APP: X[%d]=%.1f, X[%d]=%.1f -> Q = %.6f | %s\n",
            t, app[i], t - k, app[i - k], q_app,
            (state_app == 1) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

        q_log = calc_q(log_v[i], log_v[i - k]);
        state_log = get_state(prev_q_log, q_log, L);
        prev_q_log = q_log;
        printf("LOG: X[%d]=%.1f, X[%d]=%.1f -> Q = %.6f | %s\n",
            t, log_v[i], t - k, log_v[i - k], q_log,
            (state_log == 1) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");

        if (is_incident(state_ssd, state_app, state_log) && (t <= D)) {
            inc.time = t;
            inc.type = 1;
            inc.value = (state_ssd == 1) ? q_ssd : ((state_app == 1) ? q_app : q_log);

            printf("-> ИНЦИДЕНТ! Время=%d, Тип=%d, Значение=%.6f\n",
                inc.time, inc.type, inc.value);
        }
        else {
            printf("-> Инцидентов нет\n");
        }

        printf("\n");
    }

    return 0;
}

/*
 * Вычисление производного показателя Q (квадрат относительного изменения).
 * Параметры: x_curr — текущее измерение X[i], x_prev — измерение X[i-k].
 * Возвращает: значение Q или 0.0f при делении на ноль.
 */
float calc_q(float x_curr, float x_prev) {
    float diff;
    if (fabsf(x_prev) < 1e-6f) {
        return 0.0f;
    }
    diff = (x_curr - x_prev) / x_prev;
    return diff * diff;
}

/*
 * Определение состояния компонента по правилу «два подряд |Q| > L».
 * Параметры: q_prev — предыдущее Q, q_curr — текущее Q, l — порог L.
 * Возвращает: 1 (ПРЕДУПРЕЖДЕНИЕ) или 0 (НОРМА).
 */
int get_state(float q_prev, float q_curr, float l) {
    if (fabsf(q_prev) > l && fabsf(q_curr) > l) {
        return 1;
    }
    return 0;
}

/*
 * Проверка условия возникновения инцидента по правилу «Два из трёх».
 * Параметры: st_ssd, st_app, st_log — состояния компонентов (0 или 1).
 * Возвращает: 1 при наличии инцидента, иначе 0.
 */
int is_incident(int st_ssd, int st_app, int st_log) {
    return (st_ssd != 0) + (st_app != 0) + (st_log != 0) >= 2;
}
