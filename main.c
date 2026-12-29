/*
 * Автор: Филимонова Н. И., группа бОТИ-261
 * Курсовой проект: «Реализация программы контроля облачной инфраструктуры» (Вариант 29)
 */

/*
 * Главный модуль программы: консольный интерфейс пользователя, циклическое меню,
 * загрузка телеметрии из файла или с клавиатуры, настройка параметров,
 * вывод временных рядов, результатов анализа и сохранение журнала инцидентов.
 */

#define _CRT_SECURE_NO_WARNINGS

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>

#include "telemetry.h"

#define DEFAULT_LOG_FILE "incidents.log"
#define MIN_MANUAL_POINTS 2
#define MAX_MANUAL_POINTS 100

/* Прототипы функций пользовательского интерфейса */
int input_manual_telemetry(TelemetryDataset *ds);
void print_dataset_table(const TelemetryDataset *ds);
void print_analysis_results(const AnalysisResult *res, const AnalysisConfig *cfg);

int main(void) {
	TelemetryDataset dataset = { NULL, 0, 0, 0, 0, 0 };
	AnalysisResult result = { NULL, 0, NULL, 0, 0 };
	AnalysisConfig config = { DEFAULT_K, DEFAULT_L, DEFAULT_D };
	char filename[PATH_MAX_LEN] = "data/variant29.txt";
	int choice = -1;
	int has_result = 0;
	int new_k;
	float new_l;
	int new_d;

	setlocale(LC_ALL, "RUS");
	setlocale(LC_NUMERIC, "C");

	printf("================================================================\n");
	printf("  Программа контроля облачной инфраструктуры (Вариант 29)\n");
	printf("================================================================\n");
	printf("Назначение: загрузка телеметрии компонентов SSD, APP, LOG из файла\n");
	printf("(формат Б: значение время компонент, тип последовательности 6)\n");
	printf("или с клавиатуры, расчёт производного показателя Q,\n");
	printf("выявление серий отклонений и регистрация инцидентов.\n\n");

	while (choice != 0) {
		printf("----------------------------------------------------------------\n");
		printf("Параметры: k = %d | L = %.2f | D = %d | Отсчётов: %d\n",
			config.k, config.l_threshold, config.d_window, dataset.size);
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
			printf("Ошибка ввода пункта меню.\n");
			break;
		}

		switch (choice) {
		case 1:	/* Загрузка телеметрии из файла */
			printf("Введите путь к файлу (например, data/variant29.txt): ");
			if (scanf("%259s", filename) == 1 && load_telemetry_file(filename, &dataset)) {
				has_result = 0;
				printf("Файл '%s' успешно загружен.\n", filename);
				printf("Принято записей: %d | Отсчётов: %d | Повторов: %d | Пропущено: %d\n\n",
					dataset.total_records, dataset.size,
					dataset.duplicate_records, dataset.skipped_records);
			} else {
				printf("Ошибка: не удалось открыть или разобрать файл '%s'.\n\n", filename);
			}
			break;

		case 2:	/* Ручной ввод телеметрии */
			if (input_manual_telemetry(&dataset)) {
				has_result = 0;
				printf("Ручной ввод завершён. Загружено отсчётов: %d.\n\n", dataset.size);
			} else {
				printf("Ошибка ручного ввода данных.\n\n");
			}
			break;

		case 3:	/* Вывод таблицы временных рядов */
			print_dataset_table(&dataset);
			break;

		case 4:	/* Настройка параметров анализа */
			printf("Введите шаг k (>= 1), порог L (>= 0) и окно D (0 - без огранич.): ");
			if (scanf("%d %f %d", &new_k, &new_l, &new_d) == 3 &&
				new_k >= 1 && new_l >= 0.0f && new_d >= 0) {
				config.k = new_k;
				config.l_threshold = new_l;
				config.d_window = new_d;
				has_result = 0;
				printf("Параметры обновлены: k = %d, L = %.2f, D = %d.\n\n",
					config.k, config.l_threshold, config.d_window);
			} else {
				printf("Ошибка: некорректные параметры анализа.\n\n");
			}
			break;

		case 5:	/* Выполнение анализа динамики */
			if (analyze_telemetry(&dataset, &config, &result)) {
				has_result = 1;
				print_analysis_results(&result, &config);
			} else {
				printf("Невозможно выполнить анализ (загрузите данные и проверьте k < числа отсчётов).\n\n");
			}
			break;

		case 6:	/* Сохранение журнала инцидентов */
			if (!has_result) {
				printf("Сначала выполните анализ динамики (п. 5).\n\n");
			} else if (save_incidents_to_file(DEFAULT_LOG_FILE, &result, &config)) {
				printf("Журнал инцидентов сохранён в файл '%s'.\n\n", DEFAULT_LOG_FILE);
			} else {
				printf("Ошибка записи журнала в файл '%s'.\n\n", DEFAULT_LOG_FILE);
			}
			break;

		case 0:	/* Выход из программы */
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

/*
 * Выполняет ручной ввод значений временных рядов с клавиатуры для компонентов SSD, APP и LOG.
 * ds - указатель на набор данных (предыдущие данные очищаются).
 * Возвращает: OP_OK (1) при успешном вводе, OP_ERROR (0) при ошибке ввода или памяти.
 */
int input_manual_telemetry(TelemetryDataset *ds) {
	const char *names[COMP_COUNT] = { "SSD", "APP", "LOG" };
	Measurement item;
	int n;
	int c;
	int i;

	printf("Введите количество отсчётов N (%d..%d): ", MIN_MANUAL_POINTS, MAX_MANUAL_POINTS);
	if (scanf("%d", &n) != 1 || n < MIN_MANUAL_POINTS || n > MAX_MANUAL_POINTS) {
		return OP_ERROR;
	}

	free_dataset(ds);

	for (c = 0; c < COMP_COUNT; c++) {
		printf("Введите %d значений для компонента %s через пробел:\n", n, names[c]);
		for (i = 0; i < n; i++) {
			if (scanf("%f", &item.value) != 1) {
				free_dataset(ds);
				return OP_ERROR;
			}
			item.time = i + 1;
			item.comp_index = c;
			if (!add_measurement(ds, item)) {
				free_dataset(ds);
				return OP_ERROR;
			}
		}
	}

	finalize_dataset(ds);
	return OP_OK;
}

/*
 * Выводит на экран таблицу загруженных временных рядов по отсчётам времени,
 * указывая число измерений при объединении повторов (тип последовательности 6).
 * ds - указатель на набор данных телеметрии.
 */
void print_dataset_table(const TelemetryDataset *ds) {
	int i;
	int c;

	if (ds->size == 0) {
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

/*
 * Выводит пошаговые результаты расчёта показателя Q, состояния компонентов
 * и итоговый массив обнаруженных инцидентов.
 * res - указатель на структуру результатов анализа;
 * cfg - указатель на параметры анализа.
 */
void print_analysis_results(const AnalysisResult *res, const AnalysisConfig *cfg) {
	const char *names[COMP_COUNT] = { "SSD", "APP", "LOG" };
	const AnalysisRow *row;
	int i;
	int c;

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
			printf("  %s: ", names[c]);
			switch (row->q_status[c]) {
			case Q_STATUS_OK:	/* успешный расчёт Q */
				printf("X[%d]=%.2f, X[%d]=%.2f -> Q = %.6f | %s\n",
					row->time, row->x_curr[c],
					row->prev_time, row->x_prev[c],
					row->q[c],
					(row->state[c] == STATE_WARNING) ? "ПРЕДУПРЕЖДЕНИЕ" : "НОРМА");
				break;
			case Q_STATUS_NO_PAIR:	/* первые k отсчётов */
				printf("X[%d]=%.2f -> Q = Н/Д (нет пары) | НОРМА\n",
					row->time, row->x_curr[c]);
				break;
			case Q_STATUS_NO_DATA:	/* пропуск измерения */
				printf("нет данных для пары -> Q = Н/Д | НОРМА\n");
				break;
			case Q_STATUS_DIV_ZERO:	/* защита от деления на ноль */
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
