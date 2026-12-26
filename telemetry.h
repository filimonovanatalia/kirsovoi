/*
 * Автор: Филимонова Н. И., группа бОТИ-261
 * Курсовой проект: «Реализация программы контроля облачной инфраструктуры» (Вариант 29)
 */

#ifndef TELEMETRY_H
#define TELEMETRY_H

/*
 * Заголовочный файл модуля обработки телеметрии облачной инфраструктуры.
 * Содержит константы варианта 29, структуры данных временных рядов и инцидентов,
 * а также прототипы функций загрузки файла, анализа динамики и записи журнала.
 */

#define COMP_COUNT 3
#define COMP_SSD 0
#define COMP_APP 1
#define COMP_LOG 2

#define DEFAULT_K 2
#define DEFAULT_L 1.0f
#define DEFAULT_D 10

#define INITIAL_CAPACITY 16
#define GROWTH_FACTOR 2
#define EPSILON 1e-6f
#define TOKEN_MAX_LEN 64
#define PATH_MAX_LEN 260

/* Состояния компонента */
#define STATE_NORMAL 0
#define STATE_WARNING 1

/* Статусы вычисления производного показателя Q */
#define Q_STATUS_OK 0
#define Q_STATUS_NO_PAIR 1
#define Q_STATUS_NO_DATA 2
#define Q_STATUS_DIV_ZERO 3

/* Типы инцидентов */
#define INCIDENT_TYPE_TWO_OF_THREE 1
#define INCIDENT_TYPE_ALL_THREE 2

/* Коды возврата операций с файлами и памятью */
#define OP_OK 1
#define OP_ERROR 0

/* Структура инцидента (по карточке Варианта 29) */
typedef struct {
	int time;
	int type;
	float value;
} Incident;

/* Параметры алгоритма анализа */
typedef struct {
	int k;
	float l_threshold;
	int d_window;
} AnalysisConfig;

/* Данные одного отсчёта времени по всем трём компонентам (тип последовательности 6) */
typedef struct {
	int time;
	float sum[COMP_COUNT];
	int count[COMP_COUNT];
	float value[COMP_COUNT];
} TimePoint;

/* Динамический набор временных рядов телеметрии */
typedef struct {
	TimePoint *points;
	int size;
	int capacity;
	int total_records;
	int skipped_records;
	int duplicate_records;
} TelemetryDataset;

/* Результаты анализа динамики на одном отсчёте */
typedef struct {
	int time;
	int prev_time;
	float x_curr[COMP_COUNT];
	float x_prev[COMP_COUNT];
	float q[COMP_COUNT];
	int q_status[COMP_COUNT];
	int state[COMP_COUNT];
	int has_incident;
	Incident incident;
} AnalysisRow;

/* Итоговые массивы результатов анализа и найденных инцидентов */
typedef struct {
	AnalysisRow *rows;
	int row_count;
	Incident *incidents;
	int incident_count;
	int incident_capacity;
} AnalysisResult;

void init_dataset(TelemetryDataset *ds);
void free_dataset(TelemetryDataset *ds);
void init_analysis_result(AnalysisResult *res);
void free_analysis_result(AnalysisResult *res);

int parse_component_code(const char *code);
const char *component_name(int comp_index);

int add_measurement(TelemetryDataset *ds, int time, int comp_index, float value);
void finalize_dataset(TelemetryDataset *ds);
int load_telemetry_file(const char *filename, TelemetryDataset *ds);

int calc_q(float x_curr, float x_prev, float *q_out);
int check_component_state(float q_prev, int prev_valid, float q_curr, int curr_valid, float threshold);
int check_incident_rule(int st_ssd, int st_app, int st_log);

int analyze_telemetry(const TelemetryDataset *ds, const AnalysisConfig *cfg, AnalysisResult *res);
int save_incidents_to_file(const char *filename, const AnalysisResult *res, const AnalysisConfig *cfg);

#endif
