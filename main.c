/*
 * Филимонова Н. И., группа бОТИ-261
 * Курсовой проект: контроль облачной инфраструктуры (Вариант 29)
 * Этапы 1-3: чтение телеметрии, расчет Q, состояния и инциденты.
 */

#define _CRT_SECURE_NO_WARNINGS

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "telemetry.h"

#define DEFAULT_DATA_FILE "data/variant29.txt"
#define DEFAULT_LOG_FILE "incidents.log"
#define LINE_BUF_LEN 256
#define MIN_MANUAL_POINTS 2
#define MAX_MANUAL_POINTS 100

void clear_input_buffer(void);
int read_line_trimmed(char *buf, int buf_size);
int input_manual_telemetry(TelemetryDataset *ds);
void configure_parameters(AnalysisConfig *cfg);
void print_dataset_table(const TelemetryDataset *ds);
void print_analysis_results(const AnalysisResult *res, const AnalysisConfig *cfg);

int main(void) {
    TelemetryDataset dataset;
    AnalysisResult result;
    AnalysisConfig config;
    char filename[PATH_MAX_LEN];
    int choice;
    int running;
    int has_result;

    setlocale(LC_ALL, "RUS");
    setlocale(LC_NUMERIC, "C");

    init_dataset(&dataset);
    init_analysis_result(&result);

    config.k = DEFAULT_K;
    config.l_threshold = DEFAULT_L;
    config.d_window = DEFAULT_D;
    running = 1;
    has_result = 0;

    printf("================================================================\n");
    printf("  Программа контроля облачной инфраструктуры (Вариант 29)\n");
    printf("================================================================\n");
    printf("Назначение: загрузка телеметрии компонентов SSD, APP, LOG из файла\n");
    printf("(формат Б: значение время компонент, тип последовательности 6)\n");
    printf("или с клавиатуры, расчёт производного показателя Q,\n");
    printf("выявление серий отклонений и регистрация инцидентов.\n\n");

    while (running) {
        printf("----------------------------------------------------------------\n");
        printf("Текущие параметры: k = %d | L = %.2f | D = %d%s | Отсчётов: %d\n",
            config.k, config.l_threshold, config.d_window,
            (config.d_window == 0) ? " (без огранич.)" : "",
            dataset.size);
        printf("----------------------------------------------------------------\n");
        printf("1. Загрузить телеметрию из файла\n");
        printf("2. Ввести телеметрию вручную с клавиатуры\n");
        printf("3. Просмотреть загруженные временные ряды\n");
        printf("4. Настроить параметры анализа (k, L, D)\n");
        printf("5. Выполнить анализ динамики и поиск инцидентов\n");
        printf("6. Сохранить журнал инцидентов в файл\n");
        printf("0. Выход\n");
        printf("Выберите пункт меню: ");

        if (scanf("%d", &choice) != 1) {
            printf("Ошибка ввода: необходимо ввести целое число.\n\n");
            clear_input_buffer();
            continue;
        }
        clear_input_buffer();

        switch (choice) {
        case 1:
            printf("Введите путь к файлу (Enter для '%s'): ", DEFAULT_DATA_FILE);
            if (!read_line_trimmed(filename, PATH_MAX_LEN) || filename[0] == '\0') {
                strcpy(filename, DEFAULT_DATA_FILE);
            }
            if (load_telemetry_file(filename, &dataset)) {
                has_result = 0;
                free_analysis_result(&result);
                printf("Файл '%s' успешно загружен.\n", filename);
                printf("Принято записей: %d | Уникальных отсчётов: %d | "
                    "Повторных на отсчёте: %d | Пропущено некорректных: %d\n\n",
                    dataset.total_records, dataset.size,
                    dataset.duplicate_records, dataset.skipped_records);
            } else {
                printf("Ошибка: не удалось открыть или разобрать файл '%s'.\n\n", filename);
            }
            break;

        case 2:
            if (input_manual_telemetry(&dataset)) {
                has_result = 0;
                free_analysis_result(&result);
                printf("Ручной ввод успешно завершён. Загружено отсчётов: %d.\n\n",
                    dataset.size);
            } else {
                printf("Ручной ввод прерван из-за ошибки.\n\n");
            }
            break;

        case 3:
            print_dataset_table(&dataset);
            break;

        case 4:
            configure_parameters(&config);
            has_result = 0;
            break;

        case 5:
            if (dataset.size == 0) {
                printf("Сначала загрузите данные из файла (п. 1) или введите вручную (п. 2).\n\n");
            } else if (config.k >= dataset.size) {
                printf("Ошибка: шаг сравнения k = %d должен быть меньше числа отсчётов (%d).\n\n",
                    config.k, dataset.size);
            } else if (analyze_telemetry(&dataset, &config, &result)) {
                has_result = 1;
                print_analysis_results(&result, &config);
            } else {
                printf("Ошибка при выполнении анализа телеметрии.\n\n");
            }
            break;

        case 6:
            if (!has_result) {
                printf("Сначала выполните анализ динамики (п. 5).\n\n");
                break;
            }
            printf("Введите имя файла журнала (Enter для '%s'): ", DEFAULT_LOG_FILE);
            if (!read_line_trimmed(filename, PATH_MAX_LEN) || filename[0] == '\0') {
                strcpy(filename, DEFAULT_LOG_FILE);
            }
            if (save_incidents_to_file(filename, &result, &config)) {
                printf("Журнал инцидентов успешно сохранён в файл '%s'.\n\n", filename);
            } else {
                printf("Ошибка при сохранении журнала в файл '%s'.\n\n", filename);
            }
            break;

        case 0:
            running = 0;
            printf("Завершение работы программы.\n");
            break;

        default:
            printf("Неизвестный пункт меню. Повторите выбор.\n\n");
            break;
        }
    }

    free_analysis_result(&result);
    free_dataset(&dataset);
    return 0;
}

void clear_input_buffer(void) {
    int ch;

    while ((ch = getchar()) != '\n' && ch != EOF) {
    }
}

int read_line_trimmed(char *buf, int buf_size) {
    if (buf == NULL || buf_size <= 0) {
        return OP_ERROR;
    }
    if (fgets(buf, buf_size, stdin) == NULL) {
        return OP_ERROR;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    return OP_OK;
}

int input_manual_telemetry(TelemetryDataset *ds) {
    int n;
    int c;
    int i;
    float val;

    if (ds == NULL) {
        return OP_ERROR;
    }

    printf("Введите количество отсчётов N (%d..%d): ", MIN_MANUAL_POINTS, MAX_MANUAL_POINTS);
    if (scanf("%d", &n) != 1 || n < MIN_MANUAL_POINTS || n > MAX_MANUAL_POINTS) {
        printf("Ошибка: некорректное количество отсчётов.\n");
        clear_input_buffer();
        return OP_ERROR;
    }
    clear_input_buffer();

    free_dataset(ds);

    for (c = 0; c < COMP_COUNT; c++) {
        printf("Введите %d значений для компонента %s через пробел:\n", n, component_name(c));
        for (i = 0; i < n; i++) {
            if (scanf("%f", &val) != 1) {
                printf("Ошибка ввода значения #%d для компонента %s.\n", i + 1, component_name(c));
                clear_input_buffer();
                free_dataset(ds);
                return OP_ERROR;
            }
            if (!add_measurement(ds, i + 1, c, val)) {
                clear_input_buffer();
                free_dataset(ds);
                return OP_ERROR;
            }
        }
        clear_input_buffer();
    }

    finalize_dataset(ds);
    return OP_OK;
}

void configure_parameters(AnalysisConfig *cfg) {
    int new_k;
    float new_l;
    int new_d;

    if (cfg == NULL) {
        return;
    }

    printf("Введите шаг сравнения k (целое >= 1, сейчас %d): ", cfg->k);
    if (scanf("%d", &new_k) != 1 || new_k < 1) {
        printf("Ошибка: k должно быть целым числом >= 1.\n\n");
        clear_input_buffer();
        return;
    }
    clear_input_buffer();

    printf("Введите пороговый критерий L (>= 0, сейчас %.2f): ", cfg->l_threshold);
    if (scanf("%f", &new_l) != 1 || new_l < 0.0f) {
        printf("Ошибка: L должно быть неотрицательным числом.\n\n");
        clear_input_buffer();
        return;
    }
    clear_input_buffer();

    printf("Введите окно наблюдения D (0 - без ограничения, сейчас %d): ", cfg->d_window);
    if (scanf("%d", &new_d) != 1 || new_d < 0) {
        printf("Ошибка: D должно быть целым числом >= 0.\n\n");
        clear_input_buffer();
        return;
    }
    clear_input_buffer();

    cfg->k = new_k;
    cfg->l_threshold = new_l;
    cfg->d_window = new_d;
    printf("Параметры обновлены: k = %d, L = %.2f, D = %d.\n\n",
        cfg->k, cfg->l_threshold, cfg->d_window);
}

void print_dataset_table(const TelemetryDataset *ds) {
    int i;
    int c;

    if (ds == NULL || ds->size == 0) {
        printf("Набор данных пуст.\n\n");
        return;
    }

    printf("\nЗагруженные временные ряды (отсчётов: %d, всего записей: %d):\n",
        ds->size, ds->total_records);
    printf("----------------------------------------------------------------\n");
    printf("%-8s | %-16s | %-16s | %-16s\n", "Отсчёт", "SSD", "APP", "LOG");
    printf("----------------------------------------------------------------\n");

    for (i = 0; i < ds->size; i++) {
        printf("%-8d", ds->points[i].time);
        for (c = 0; c < COMP_COUNT; c++) {
            if (ds->points[i].count[c] == 0) {
                printf(" | %-16s", "нет данных");
            } else if (ds->points[i].count[c] == 1) {
                printf(" | %-16.2f", ds->points[i].value[c]);
            } else {
                printf(" | %7.2f (%d изм.)",
                    ds->points[i].value[c], ds->points[i].count[c]);
            }
        }
        printf("\n");
    }
    printf("----------------------------------------------------------------\n\n");
}

void print_analysis_results(const AnalysisResult *res, const AnalysisConfig *cfg) {
    int i;
    int c;
    const AnalysisRow *row;

    if (res == NULL || cfg == NULL || res->row_count == 0) {
        printf("Нет результатов для отображения.\n\n");
        return;
    }

    printf("\nРезультаты анализа динамики (k = %d, L = %.2f, D = %d):\n\n",
        cfg->k, cfg->l_threshold, cfg->d_window);

    for (i = 0; i < res->row_count; i++) {
        row = &res->rows[i];

        if (i < cfg->k) {
            printf("--- Отсчёт %d (первые k=%d отсчётов: пара X[i-k] недоступна) ---\n",
                row->time, cfg->k);
        } else {
            printf("--- Отсчёт %d (в паре с отсчётом %d) ---\n",
                row->time, row->prev_time);
        }

        for (c = 0; c < COMP_COUNT; c++) {
            printf("  %s: ", component_name(c));
            switch (row->q_status[c]) {
            case Q_STATUS_OK:
                printf("X[%d]=%.2f, X[%d]=%.2f -> Q = %.6f | %s\n",
                    row->time, row->x_curr[c],
                    row->prev_time, row->x_prev[c],
                    row->q[c],
                    (row->state[c] == STATE_WARNING) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");
                break;
            case Q_STATUS_NO_PAIR:
                printf("X[%d]=%.2f -> Q = Н/Д (нет пары) | НОРМА\n",
                    row->time, row->x_curr[c]);
                break;
            case Q_STATUS_NO_DATA:
                printf("нет данных для пары -> Q = Н/Д | НОРМА\n");
                break;
            case Q_STATUS_DIV_ZERO:
                printf("X[%d]=%.2f, X[%d]=%.2f -> ОШИБКА (деление на 0) | НОРМА\n",
                    row->time, row->x_curr[c],
                    row->prev_time, row->x_prev[c]);
                break;
            default:
                printf("неизвестный статус\n");
                break;
            }
        }

        if (row->has_incident) {
            printf("  -> ИНЦИДЕНТ! Время = %d, Тип = %d, Макс. Q = %.6f\n\n",
                row->incident.time, row->incident.type, row->incident.value);
        } else {
            printf("  -> Инцидентов нет\n\n");
        }
    }

    printf("================================================================\n");
    printf("Массив обнаруженных инцидентов (всего: %d):\n", res->incident_count);
    if (res->incident_count == 0) {
        printf("  Инциденты не зафиксированы.\n");
    } else {
        for (i = 0; i < res->incident_count; i++) {
            printf("  [%d] Время = %d | Тип = %d (%s) | Значение Q = %.6f\n",
                i + 1,
                res->incidents[i].time,
                res->incidents[i].type,
                (res->incidents[i].type == INCIDENT_TYPE_ALL_THREE)
                    ? "все 3 компонента"
                    : "2 из 3 компонентов",
                res->incidents[i].value);
        }
    }
    printf("================================================================\n\n");
}


