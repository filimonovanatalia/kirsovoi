/*
 * Автор: Филимонова Н. И., группа бОТИ-261
 * Курсовой проект: «Реализация программы контроля облачной инфраструктуры» (Вариант 29)
 */

/*
 * Реализация модуля обработки телеметрии:
 * чтение файла формата Б (значение - время - компонент, разделитель - пробел),
 * учёт повторных измерений одного компонента на одном отсчёте (тип последовательности 6),
 * расчёт производного показателя Q, оценка состояний и формирование массива инцидентов.
 */

#define _CRT_SECURE_NO_WARNINGS

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "telemetry.h"

/* Прототип внутренней функции добавления инцидента */
static int append_incident(AnalysisResult *res, Incident inc);

/*
 * Освобождает динамическую память набора данных телеметрии и обнуляет поля структуры.
 * ds - указатель на набор данных.
 * Побочные эффекты: освобождает память ds->points.
 */
void free_dataset(TelemetryDataset *ds) {
	free(ds->points);
	ds->points = NULL;
	ds->size = 0;
	ds->capacity = 0;
	ds->total_records = 0;
	ds->skipped_records = 0;
	ds->duplicate_records = 0;
}

/*
 * Освобождает динамическую память массивов результатов анализа и инцидентов.
 * res - указатель на структуру результатов.
 * Побочные эффекты: освобождает память res->rows и res->incidents.
 */
void free_analysis_result(AnalysisResult *res) {
	free(res->rows);
	free(res->incidents);
	res->rows = NULL;
	res->row_count = 0;
	res->incidents = NULL;
	res->incident_count = 0;
	res->incident_capacity = 0;
}

/*
 * Преобразует строковый код компонента в его индекс (0..2).
 * code - строка с кодом компонента ("SSD", "APP", "LOG").
 * Возвращает: индекс компонента (0, 1, 2) или -1 при неизвестном коде.
 */
int parse_component_code(const char *code) {
	if (strcmp(code, "SSD") == 0) {
		return COMP_SSD;
	}
	if (strcmp(code, "APP") == 0) {
		return COMP_APP;
	}
	if (strcmp(code, "LOG") == 0) {
		return COMP_LOG;
	}
	return -1;
}

/*
 * Добавляет одно телеметрическое измерение в набор данных с поддержкой
 * динамического расширения и учёта повторных измерений (тип последовательности 6).
 * ds - указатель на набор данных;
 * item - структура с номером отсчёта, индексом компонента и значением показателя.
 * Возвращает: OP_OK (1) при успехе, OP_ERROR (0) при неверных данных или нехватке памяти.
 */
int add_measurement(TelemetryDataset *ds, Measurement item) {
	int i;
	int found_idx;
	int new_cap;
	TimePoint *tmp;
	int c;

	if (item.time <= 0 || item.comp_index < 0 || item.comp_index >= COMP_COUNT) {
		return OP_ERROR;
	}

	found_idx = -1;
	for (i = 0; i < ds->size; i++) {
		if (ds->points[i].time == item.time) {
			found_idx = i;
			break;
		}
	}

	if (found_idx == -1) {
		if (ds->size >= ds->capacity) {
			new_cap = (ds->capacity == 0) ? INITIAL_CAPACITY : ds->capacity * GROWTH_FACTOR;
			tmp = (TimePoint *)realloc(ds->points, (size_t)new_cap * sizeof(TimePoint));
			if (tmp == NULL) {
				return OP_ERROR;
			}
			ds->points = tmp;
			ds->capacity = new_cap;
		}

		found_idx = ds->size;
		ds->points[found_idx].time = item.time;
		for (c = 0; c < COMP_COUNT; c++) {
			ds->points[found_idx].sum[c] = 0.0f;
			ds->points[found_idx].count[c] = 0;
			ds->points[found_idx].value[c] = 0.0f;
		}
		ds->size++;
	}

	if (ds->points[found_idx].count[item.comp_index] > 0) {
		ds->duplicate_records++;
	}
	ds->points[found_idx].sum[item.comp_index] += item.value;
	ds->points[found_idx].count[item.comp_index]++;
	ds->total_records++;

	return OP_OK;
}

/*
 * Упорядочивает отсчёты по возрастанию времени (сортировка вставками)
 * и вычисляет итоговое среднее значение показателя на каждом отсчёте.
 * ds - указатель на набор данных телеметрии.
 * Побочные эффекты: изменяет порядок ds->points и заполняет поле value[].
 */
void finalize_dataset(TelemetryDataset *ds) {
	int i;
	int j;
	int c;
	TimePoint key;

	for (i = 1; i < ds->size; i++) {
		key = ds->points[i];
		j = i - 1;
		while (j >= 0 && ds->points[j].time > key.time) {
			ds->points[j + 1] = ds->points[j];
			j--;
		}
		ds->points[j + 1] = key;
	}

	for (i = 0; i < ds->size; i++) {
		for (c = 0; c < COMP_COUNT; c++) {
			if (ds->points[i].count[c] > 0) {
				ds->points[i].value[c] = ds->points[i].sum[c] / (float)ds->points[i].count[c];
			} else {
				ds->points[i].value[c] = 0.0f;
			}
		}
	}
}

/*
 * Считывает телеметрию из текстового файла формата Б (значение время компонент).
 * filename - путь к входному файлу;
 * ds - указатель на структуру набора данных (предыдущие данные очищаются).
 * Возвращает: OP_OK (1) при успешной загрузке, OP_ERROR (0) при ошибке файла или памяти.
 */
int load_telemetry_file(const char *filename, TelemetryDataset *ds) {
	FILE *file;
	char tok_comp[TOKEN_MAX_LEN];
	Measurement item;
	float val;
	int t;
	int read_count;

	free_dataset(ds);

	file = fopen(filename, "r");
	if (file == NULL) {
		return OP_ERROR;
	}

	while ((read_count = fscanf(file, "%f %d %63s", &val, &t, tok_comp)) == 3) {
		item.value = val;
		item.time = t;
		item.comp_index = parse_component_code(tok_comp);

		if (item.time <= 0 || item.comp_index < 0) {
			ds->skipped_records++;
			continue;
		}

		if (!add_measurement(ds, item)) {
			fclose(file);
			free_dataset(ds);
			return OP_ERROR;
		}
	}

	if (read_count > 0 && read_count < 3) {
		ds->skipped_records++;
	}

	fclose(file);

	if (ds->size == 0) {
		return OP_ERROR;
	}

	finalize_dataset(ds);
	return OP_OK;
}

/*
 * Вычисляет производный показатель Q = ((x_curr - x_prev) / x_prev)^2.
 * x_curr - текущее значение показателя X[i];
 * x_prev - опорное значение показателя X[i - k];
 * q_out - указатель для записи результата Q.
 * Возвращает: Q_STATUS_OK при успехе, Q_STATUS_DIV_ZERO при |x_prev| < EPSILON.
 */
int calc_q(float x_curr, float x_prev, float *q_out) {
	float ratio;

	if (fabsf(x_prev) < EPSILON) {
		*q_out = 0.0f;
		return Q_STATUS_DIV_ZERO;
	}
	ratio = (x_curr - x_prev) / x_prev;
	*q_out = ratio * ratio;
	return Q_STATUS_OK;
}

/*
 * Определяет состояние компонента по правилу «Серия отклонений»:
 * если |Q| > L два валидных измерения подряд, состояние ПРЕДУПРЕЖДЕНИЕ (1), иначе НОРМА (0).
 * q_prev - значение Q на предыдущем отсчёте;
 * q_curr - текущее значение Q;
 * threshold - пороговое значение L.
 * Возвращает: STATE_WARNING (1) или STATE_NORMAL (0).
 */
int check_component_state(float q_prev, float q_curr, float threshold) {
	if (fabsf(q_prev) > threshold && fabsf(q_curr) > threshold) {
		return STATE_WARNING;
	}
	return STATE_NORMAL;
}

/*
 * Проверяет правило фиксации инцидента «Два из трёх»:
 * не менее двух компонентов одновременно находятся в состоянии ПРЕДУПРЕЖДЕНИЕ.
 * st_ssd, st_app, st_log - состояния компонентов SSD, APP и LOG.
 * Возвращает: 0 (нет инцидента), 1 (2 из 3 компонентов) или 2 (все 3 компонента).
 */
int check_incident_rule(int st_ssd, int st_app, int st_log) {
	int problem_count;

	problem_count = (st_ssd != STATE_NORMAL) + (st_app != STATE_NORMAL) + (st_log != STATE_NORMAL);
	if (problem_count == COMP_COUNT) {
		return INCIDENT_TYPE_ALL_THREE;
	}
	if (problem_count >= 2) {
		return INCIDENT_TYPE_TWO_OF_THREE;
	}
	return 0;
}

/*
 * Выполняет анализ динамики по загруженному набору временных рядов,
 * заполняет массив строк анализа и формирует массив обнаруженных инцидентов.
 * ds - указатель на набор телеметрии;
 * cfg - указатель на параметры анализа (k, L, D);
 * res - указатель на структуру результатов (предыдущие данные очищаются).
 * Возвращает: OP_OK (1) при успехе, OP_ERROR (0) при неверных параметрах или нехватке памяти.
 */
int analyze_telemetry(const TelemetryDataset *ds, const AnalysisConfig *cfg, AnalysisResult *res) {
	int i;
	int c;
	float prev_q[COMP_COUNT] = { 0.0f, 0.0f, 0.0f };
	int prev_valid[COMP_COUNT] = { 0, 0, 0 };
	int inc_type;
	float max_q;
	int has_max;

	if (ds->size <= 0 || cfg->k < 1 || cfg->k >= ds->size || cfg->l_threshold < 0.0f) {
		return OP_ERROR;
	}

	free_analysis_result(res);

	res->rows = (AnalysisRow *)calloc((size_t)ds->size, sizeof(AnalysisRow));
	if (res->rows == NULL) {
		return OP_ERROR;
	}
	res->row_count = ds->size;

	for (i = 0; i < ds->size; i++) {
		res->rows[i].time = ds->points[i].time;
		res->rows[i].prev_time = (i >= cfg->k) ? ds->points[i - cfg->k].time : 0;
		res->rows[i].has_incident = 0;

		for (c = 0; c < COMP_COUNT; c++) {
			res->rows[i].x_curr[c] = ds->points[i].value[c];
			res->rows[i].x_prev[c] = (i >= cfg->k) ? ds->points[i - cfg->k].value[c] : 0.0f;
			res->rows[i].q[c] = 0.0f;
			res->rows[i].state[c] = STATE_NORMAL;

			if (i < cfg->k) {
				res->rows[i].q_status[c] = Q_STATUS_NO_PAIR;
				prev_valid[c] = 0;
			} else if (ds->points[i].count[c] == 0 || ds->points[i - cfg->k].count[c] == 0) {
				res->rows[i].q_status[c] = Q_STATUS_NO_DATA;
				prev_valid[c] = 0;
			} else {
				res->rows[i].q_status[c] = calc_q(
					ds->points[i].value[c],
					ds->points[i - cfg->k].value[c],
					&res->rows[i].q[c]
				);

				if (res->rows[i].q_status[c] == Q_STATUS_OK) {
					if (prev_valid[c]) {
						res->rows[i].state[c] = check_component_state(
							prev_q[c],
							res->rows[i].q[c],
							cfg->l_threshold
						);
					}
					prev_q[c] = res->rows[i].q[c];
					prev_valid[c] = 1;
				} else {
					prev_valid[c] = 0;
				}
			}
		}

		inc_type = check_incident_rule(
			res->rows[i].state[COMP_SSD],
			res->rows[i].state[COMP_APP],
			res->rows[i].state[COMP_LOG]
		);

		if (inc_type != 0 && (cfg->d_window <= 0 || res->rows[i].time <= cfg->d_window)) {
			max_q = 0.0f;
			has_max = 0;
			for (c = 0; c < COMP_COUNT; c++) {
				if (res->rows[i].state[c] == STATE_WARNING) {
					if (!has_max || res->rows[i].q[c] > max_q) {
						max_q = res->rows[i].q[c];
						has_max = 1;
					}
				}
			}

			res->rows[i].has_incident = 1;
			res->rows[i].incident.time = res->rows[i].time;
			res->rows[i].incident.type = inc_type;
			res->rows[i].incident.value = max_q;

			if (!append_incident(res, res->rows[i].incident)) {
				free_analysis_result(res);
				return OP_ERROR;
			}
		}
	}

	return OP_OK;
}

/*
 * Сохраняет журнал обнаруженных инцидентов и параметры расчёта в текстовый файл.
 * filename - путь к выходному файлу журнала;
 * res - указатель на результаты анализа;
 * cfg - указатель на параметры анализа.
 * Возвращает: OP_OK (1) при успешной записи, OP_ERROR (0) при ошибке открытия файла.
 */
int save_incidents_to_file(const char *filename, const AnalysisResult *res, const AnalysisConfig *cfg) {
	FILE *file;
	int i;

	file = fopen(filename, "w");
	if (file == NULL) {
		return OP_ERROR;
	}

	fprintf(file, "Журнал инцидентов облачной инфраструктуры (Вариант 29)\n");
	fprintf(file, "Параметры анализа: k = %d; L = %.3f; D = %d\n",
		cfg->k, cfg->l_threshold, cfg->d_window);
	fprintf(file, "Обработано отсчётов: %d; Зафиксировано инцидентов: %d\n",
		res->row_count, res->incident_count);
	fprintf(file, "------------------------------------------------------------\n");

	if (res->incident_count == 0) {
		fprintf(file, "Инциденты не обнаружены.\n");
	} else {
		fprintf(file, "%-8s | %-6s | %-14s | %-22s\n",
			"Отсчёт", "Тип", "Макс. Q", "Описание");
		fprintf(file, "------------------------------------------------------------\n");
		for (i = 0; i < res->incident_count; i++) {
			fprintf(file, "%-8d | %-6d | %-14.6f | %s\n",
				res->incidents[i].time,
				res->incidents[i].type,
				res->incidents[i].value,
				(res->incidents[i].type == INCIDENT_TYPE_ALL_THREE)
					? "Все 3 компонента"
					: "2 из 3 компонентов");
		}
	}

	fclose(file);
	return OP_OK;
}

/*
 * Добавляет запись инцидента в динамический массив res->incidents.
 * res - указатель на структуру результатов анализа;
 * inc - добавляемая структура инцидента.
 * Возвращает: OP_OK (1) при успехе, OP_ERROR (0) при нехватке памяти.
 */
static int append_incident(AnalysisResult *res, Incident inc) {
	int new_cap;
	Incident *tmp;

	if (res->incident_count >= res->incident_capacity) {
		new_cap = (res->incident_capacity == 0)
			? INITIAL_CAPACITY
			: res->incident_capacity * GROWTH_FACTOR;
		tmp = (Incident *)realloc(res->incidents, (size_t)new_cap * sizeof(Incident));
		if (tmp == NULL) {
			return OP_ERROR;
		}
		res->incidents = tmp;
		res->incident_capacity = new_cap;
	}

	res->incidents[res->incident_count] = inc;
	res->incident_count++;
	return OP_OK;
}/*
 * Филимонова Н. И., группа бОТИ-261
 * Курсовой проект: контроль облачной инфраструктуры (Вариант 29)
 * Этапы 1-3: чтение телеметрии, расчет Q, состояния и инциденты.
 */

#define _CRT_SECURE_NO_WARNINGS

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "telemetry.h"

static int parse_float_token(const char *token, float *out_value);
static int parse_int_token(const char *token, int *out_value);
static int append_incident(AnalysisResult *res, Incident inc);

void init_dataset(TelemetryDataset *ds) {
    if (ds == NULL) {
        return;
    }
    ds->points = NULL;
    ds->size = 0;
    ds->capacity = 0;
    ds->total_records = 0;
    ds->skipped_records = 0;
    ds->duplicate_records = 0;
}

void free_dataset(TelemetryDataset *ds) {
    if (ds == NULL) {
        return;
    }
    free(ds->points);
    init_dataset(ds);
}

void init_analysis_result(AnalysisResult *res) {
    if (res == NULL) {
        return;
    }
    res->rows = NULL;
    res->row_count = 0;
    res->incidents = NULL;
    res->incident_count = 0;
    res->incident_capacity = 0;
}

void free_analysis_result(AnalysisResult *res) {
    if (res == NULL) {
        return;
    }
    free(res->rows);
    free(res->incidents);
    init_analysis_result(res);
}

int parse_component_code(const char *code) {
    if (code == NULL) {
        return -1;
    }
    if (strcmp(code, "SSD") == 0) {
        return COMP_SSD;
    }
    if (strcmp(code, "APP") == 0) {
        return COMP_APP;
    }
    if (strcmp(code, "LOG") == 0) {
        return COMP_LOG;
    }
    return -1;
}

const char *component_name(int comp_index) {
    switch (comp_index) {
    case COMP_SSD:
        return "SSD";
    case COMP_APP:
        return "APP";
    case COMP_LOG:
        return "LOG";
    default:
        return "UNKNOWN";
    }
}

int add_measurement(TelemetryDataset *ds, int time, int comp_index, float value) {
    int i;
    int found_idx;
    int new_cap;
    TimePoint *tmp;
    int c;

    if (ds == NULL || time <= 0 || comp_index < 0 || comp_index >= COMP_COUNT) {
        return OP_ERROR;
    }

    found_idx = -1;
    for (i = 0; i < ds->size; i++) {
        if (ds->points[i].time == time) {
            found_idx = i;
            break;
        }
    }

    if (found_idx == -1) {
        if (ds->size >= ds->capacity) {
            new_cap = (ds->capacity == 0) ? INITIAL_CAPACITY : ds->capacity * GROWTH_FACTOR;
            tmp = (TimePoint *)realloc(ds->points, (size_t)new_cap * sizeof(TimePoint));
            if (tmp == NULL) {
                return OP_ERROR;
            }
            ds->points = tmp;
            ds->capacity = new_cap;
        }

        found_idx = ds->size;
        ds->points[found_idx].time = time;
        for (c = 0; c < COMP_COUNT; c++) {
            ds->points[found_idx].sum[c] = 0.0f;
            ds->points[found_idx].count[c] = 0;
            ds->points[found_idx].value[c] = 0.0f;
        }
        ds->size++;
    }

    if (ds->points[found_idx].count[comp_index] > 0) {
        ds->duplicate_records++;
    }
    ds->points[found_idx].sum[comp_index] += value;
    ds->points[found_idx].count[comp_index]++;
    ds->total_records++;

    return OP_OK;
}

void finalize_dataset(TelemetryDataset *ds) {
    int i;
    int j;
    int c;
    TimePoint key;

    if (ds == NULL || ds->points == NULL || ds->size <= 0) {
        return;
    }

    for (i = 1; i < ds->size; i++) {
        key = ds->points[i];
        j = i - 1;
        while (j >= 0 && ds->points[j].time > key.time) {
            ds->points[j + 1] = ds->points[j];
            j--;
        }
        ds->points[j + 1] = key;
    }

    for (i = 0; i < ds->size; i++) {
        for (c = 0; c < COMP_COUNT; c++) {
            if (ds->points[i].count[c] > 0) {
                ds->points[i].value[c] = ds->points[i].sum[c] / (float)ds->points[i].count[c];
            } else {
                ds->points[i].value[c] = 0.0f;
            }
        }
    }
}

int load_telemetry_file(const char *filename, TelemetryDataset *ds) {
    FILE *file;
    char tok_val[TOKEN_MAX_LEN];
    char tok_time[TOKEN_MAX_LEN];
    char tok_comp[TOKEN_MAX_LEN];
    int read_count;
    float val;
    int t;
    int comp_idx;

    if (filename == NULL || ds == NULL) {
        return OP_ERROR;
    }

    free_dataset(ds);

    file = fopen(filename, "r");
    if (file == NULL) {
        return OP_ERROR;
    }

    while ((read_count = fscanf(file, "%63s %63s %63s", tok_val, tok_time, tok_comp)) == 3) {
        if (!parse_float_token(tok_val, &val) || !parse_int_token(tok_time, &t) || t <= 0) {
            ds->skipped_records++;
            continue;
        }

        comp_idx = parse_component_code(tok_comp);
        if (comp_idx < 0) {
            ds->skipped_records++;
            continue;
        }

        if (!add_measurement(ds, t, comp_idx, val)) {
            fclose(file);
            free_dataset(ds);
            return OP_ERROR;
        }
    }

    if (read_count > 0 && read_count < 3) {
        ds->skipped_records++;
    }

    if (fclose(file) == EOF) {
        free_dataset(ds);
        return OP_ERROR;
    }

    if (ds->size == 0) {
        return OP_ERROR;
    }

    finalize_dataset(ds);
    return OP_OK;
}

int calc_q(float x_curr, float x_prev, float *q_out) {
    float ratio;

    if (q_out == NULL) {
        return Q_STATUS_NO_DATA;
    }
    if (fabsf(x_prev) < EPSILON) {
        *q_out = 0.0f;
        return Q_STATUS_DIV_ZERO;
    }
    ratio = (x_curr - x_prev) / x_prev;
    *q_out = ratio * ratio;
    return Q_STATUS_OK;
}

int check_component_state(float q_prev, int prev_valid, float q_curr, int curr_valid, float threshold) {
    if (!prev_valid || !curr_valid) {
        return STATE_NORMAL;
    }
    if (fabsf(q_prev) > threshold && fabsf(q_curr) > threshold) {
        return STATE_WARNING;
    }
    return STATE_NORMAL;
}

int check_incident_rule(int st_ssd, int st_app, int st_log) {
    int problem_count;

    problem_count = (st_ssd != STATE_NORMAL) + (st_app != STATE_NORMAL) + (st_log != STATE_NORMAL);
    if (problem_count == COMP_COUNT) {
        return INCIDENT_TYPE_ALL_THREE;
    }
    if (problem_count >= 2) {
        return INCIDENT_TYPE_TWO_OF_THREE;
    }
    return 0;
}

int analyze_telemetry(const TelemetryDataset *ds, const AnalysisConfig *cfg, AnalysisResult *res) {
    int i;
    int c;
    float prev_q[COMP_COUNT];
    int prev_valid[COMP_COUNT];
    int inc_type;
    float max_q;
    int has_max;

    if (ds == NULL || cfg == NULL || res == NULL) {
        return OP_ERROR;
    }
    if (ds->size <= 0 || cfg->k < 1 || cfg->k >= ds->size || cfg->l_threshold < 0.0f) {
        return OP_ERROR;
    }

    free_analysis_result(res);

    res->rows = (AnalysisRow *)calloc((size_t)ds->size, sizeof(AnalysisRow));
    if (res->rows == NULL) {
        return OP_ERROR;
    }
    res->row_count = ds->size;

    for (c = 0; c < COMP_COUNT; c++) {
        prev_q[c] = 0.0f;
        prev_valid[c] = 0;
    }

    for (i = 0; i < ds->size; i++) {
        res->rows[i].time = ds->points[i].time;
        res->rows[i].prev_time = (i >= cfg->k) ? ds->points[i - cfg->k].time : 0;
        res->rows[i].has_incident = 0;

        for (c = 0; c < COMP_COUNT; c++) {
            res->rows[i].x_curr[c] = ds->points[i].value[c];
            res->rows[i].x_prev[c] = (i >= cfg->k) ? ds->points[i - cfg->k].value[c] : 0.0f;
            res->rows[i].q[c] = 0.0f;
            res->rows[i].state[c] = STATE_NORMAL;

            if (i < cfg->k) {
                res->rows[i].q_status[c] = Q_STATUS_NO_PAIR;
                prev_valid[c] = 0;
            } else if (ds->points[i].count[c] == 0 || ds->points[i - cfg->k].count[c] == 0) {
                res->rows[i].q_status[c] = Q_STATUS_NO_DATA;
                prev_valid[c] = 0;
            } else {
                res->rows[i].q_status[c] = calc_q(
                    ds->points[i].value[c],
                    ds->points[i - cfg->k].value[c],
                    &res->rows[i].q[c]
                );

                if (res->rows[i].q_status[c] == Q_STATUS_OK) {
                    res->rows[i].state[c] = check_component_state(
                        prev_q[c],
                        prev_valid[c],
                        res->rows[i].q[c],
                        1,
                        cfg->l_threshold
                    );
                    prev_q[c] = res->rows[i].q[c];
                    prev_valid[c] = 1;
                } else {
                    prev_valid[c] = 0;
                }
            }
        }

        inc_type = check_incident_rule(
            res->rows[i].state[COMP_SSD],
            res->rows[i].state[COMP_APP],
            res->rows[i].state[COMP_LOG]
        );

        if (inc_type != 0 && (cfg->d_window <= 0 || res->rows[i].time <= cfg->d_window)) {
            max_q = 0.0f;
            has_max = 0;
            for (c = 0; c < COMP_COUNT; c++) {
                if (res->rows[i].state[c] == STATE_WARNING) {
                    if (!has_max || res->rows[i].q[c] > max_q) {
                        max_q = res->rows[i].q[c];
                        has_max = 1;
                    }
                }
            }

            res->rows[i].has_incident = 1;
            res->rows[i].incident.time = res->rows[i].time;
            res->rows[i].incident.type = inc_type;
            res->rows[i].incident.value = max_q;

            if (!append_incident(res, res->rows[i].incident)) {
                free_analysis_result(res);
                return OP_ERROR;
            }
        }
    }

    return OP_OK;
}

int save_incidents_to_file(const char *filename, const AnalysisResult *res, const AnalysisConfig *cfg) {
    FILE *file;
    int i;

    if (filename == NULL || res == NULL || cfg == NULL) {
        return OP_ERROR;
    }

    file = fopen(filename, "w");
    if (file == NULL) {
        return OP_ERROR;
    }

    fprintf(file, "Журнал инцидентов облачной инфраструктуры (Вариант 29)\n");
    fprintf(file, "Параметры анализа: k = %d; L = %.3f; D = %d\n",
        cfg->k, cfg->l_threshold, cfg->d_window);
    fprintf(file, "Обработано отсчётов: %d; Зафиксировано инцидентов: %d\n",
        res->row_count, res->incident_count);
    fprintf(file, "------------------------------------------------------------\n");

    if (res->incident_count == 0) {
        fprintf(file, "Инциденты не обнаружены.\n");
    } else {
        fprintf(file, "%-8s | %-6s | %-14s | %-22s\n",
            "Отсчёт", "Тип", "Макс. Q", "Описание");
        fprintf(file, "------------------------------------------------------------\n");
        for (i = 0; i < res->incident_count; i++) {
            fprintf(file, "%-8d | %-6d | %-14.6f | %s\n",
                res->incidents[i].time,
                res->incidents[i].type,
                res->incidents[i].value,
                (res->incidents[i].type == INCIDENT_TYPE_ALL_THREE)
                    ? "Все 3 компонента"
                    : "2 из 3 компонентов");
        }
    }

    if (fclose(file) == EOF) {
        return OP_ERROR;
    }

    return OP_OK;
}

static int parse_float_token(const char *token, float *out_value) {
    char *endptr;
    double parsed;

    if (token == NULL || out_value == NULL || token[0] == '\0') {
        return OP_ERROR;
    }
    parsed = strtod(token, &endptr);
    if (endptr == token || *endptr != '\0') {
        return OP_ERROR;
    }
    *out_value = (float)parsed;
    return OP_OK;
}

static int parse_int_token(const char *token, int *out_value) {
    char *endptr;
    long parsed;

    if (token == NULL || out_value == NULL || token[0] == '\0') {
        return OP_ERROR;
    }
    parsed = strtol(token, &endptr, 10);
    if (endptr == token || *endptr != '\0') {
        return OP_ERROR;
    }
    *out_value = (int)parsed;
    return OP_OK;
}

static int append_incident(AnalysisResult *res, Incident inc) {
    int new_cap;
    Incident *tmp;

    if (res == NULL) {
        return OP_ERROR;
    }

    if (res->incident_count >= res->incident_capacity) {
        new_cap = (res->incident_capacity == 0)
            ? INITIAL_CAPACITY
            : res->incident_capacity * GROWTH_FACTOR;
        tmp = (Incident *)realloc(res->incidents, (size_t)new_cap * sizeof(Incident));
        if (tmp == NULL) {
            return OP_ERROR;
        }
        res->incidents = tmp;
        res->incident_capacity = new_cap;
    }

    res->incidents[res->incident_count] = inc;
    res->incident_count++;
    return OP_OK;
}

