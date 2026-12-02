#include <stdio.h>
#include <locale.h>
#include <math.h>

#define N 5

float calc_q(float x_curr, float x_prev);
int get_state(float q, float l, int* streak);
int is_incident(int st_ssd, int st_app, int st_log);
void print_state(int state);
int read_measurements(float ssd[], float app[], float log_v[], int n);

typedef struct {
    int time;
    int type;
    float value;
} Incident;

int main(void) {
    int k = 2;
    float L = 1.0f;
    int D = 10;
    int t;
    float q_ssd, q_app, q_log;
    int state_ssd, state_app, state_log;
    int streak_ssd = 0, streak_app = 0, streak_log = 0;
    float ssd[N], app[N], log_v[N];

    setlocale(LC_ALL, "");

    read_measurements(ssd, app, log_v, N);

    printf("Программа анализа телеметрии облачной инфраструктуры.\n"
        "Вариант 29 (компоненты: SSD, APP, LOG)\n"
        "Параметры: k = %d; L = %.1f; D = %d\n\n", k, L, D);

    for (int i = k; i < N; i++) {
        t = i + 1;
        printf("--- Отсчет %d (в паре с отсчетом %d) ---\n", t, t - k);

        q_ssd = calc_q(ssd[i], ssd[i - k]);
        state_ssd = get_state(q_ssd, L, &streak_ssd);
        printf("SSD: X[%d]=%.1f, X[%d]=%.1f -> Q = %.6f | ", t, ssd[i], t - k, ssd[i - k], q_ssd);
        print_state(state_ssd);

        q_app = calc_q(app[i], app[i - k]);
        state_app = get_state(q_app, L, &streak_app);
        printf("APP: X[%d]=%.1f, X[%d]=%.1f -> Q = %.6f | ", t, app[i], t - k, app[i - k], q_app);
        print_state(state_app);

        q_log = calc_q(log_v[i], log_v[i - k]);
        state_log = get_state(q_log, L, &streak_log);
        printf("LOG: X[%d]=%.1f, X[%d]=%.1f -> Q = %.6f | ", t, log_v[i], t - k, log_v[i - k], q_log);
        print_state(state_log);

        if (is_incident(state_ssd, state_app, state_log)) {
            Incident inc;
            inc.time = t;
            inc.type = 1;
            inc.value = q_ssd;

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

int read_measurements(float ssd[], float app[], float log_v[], int n) {
    float src_ssd[N] = { 44.7f, 44.2f, 50.6f, 51.1f, 43.7f };
    float src_app[N] = { 57.2f, 55.2f, 53.8f, 53.2f, 51.2f };
    float src_log[N] = { 30.6f, 33.6f, 35.2f, 31.3f, 34.5f };

    if (n <= 0) {
        return -1;
    }

    for (int i = 0; i < n && i < N; i++) {
        ssd[i] = src_ssd[i];
        app[i] = src_app[i];
        log_v[i] = src_log[i];
    }

    return 0;
}
float calc_q(float x_curr, float x_prev) {
    if (fabsf(x_prev) < 1e-6f) {
        return 0.0f;
    }
    float diff = (x_curr - x_prev) / x_prev;
    return diff * diff;
}
int get_state(float q, float l, int* streak) {
    if (fabsf(q) > l) {
        (*streak)++;
        if (*streak >= 2) {
            return 1;
        }
    }
    else {
        *streak = 0;
    }
    return 0;
}
void print_state(int state) {
    if (state == 1) {
        printf("ПРЕДУПРЕЖДЕНИЕ\n");
    }
    else {
        printf("НОРМА\n");
    }
}

int is_incident(int st_ssd, int st_app, int st_log) {
    return (st_ssd != 0) + (st_app != 0) + (st_log != 0) >= 2;
}





