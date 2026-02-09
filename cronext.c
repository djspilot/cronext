#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <datetime.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

/* Bitmasks voor cron velden */
typedef struct {
    uint64_t minutes;      /* 0-59 (60 bits) */
    uint32_t hours;        /* 0-23 (24 bits) */
    uint32_t days;         /* 1-31 (32 bits, bit 0 unused) */
    uint16_t months;       /* 1-12 (16 bits, bit 0 unused) */
    uint8_t weekdays;      /* 0-6 (7 bits) */
    bool day_is_wildcard;  /* true als day veld '*' was */
    bool weekday_is_wildcard; /* true als weekday veld '*' was */
} CronExpr;

/* Dagen per maand (niet-schrikkeljaar) */
static const int days_in_month[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static int is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int get_days_in_month(int year, int month) {
    if (month == 2 && is_leap_year(year)) {
        return 29;
    }
    return days_in_month[month];
}

/* Bereken dag van de week (0=zondag, 6=zaterdag) */
static int get_weekday(int year, int month, int day) {
    /* Zeller's congruence aangepast */
    if (month < 3) {
        month += 12;
        year--;
    }
    int k = year % 100;
    int j = year / 100;
    int h = (day + (13 * (month + 1)) / 5 + k + k / 4 + j / 4 - 2 * j) % 7;
    /* Converteer naar 0=zondag */
    return ((h + 6) % 7);
}

/* Parse een enkel veld van de cron expressie */
static int parse_field(const char *field, uint64_t *bitmask, int min, int max) {
    *bitmask = 0;

    if (strcmp(field, "*") == 0) {
        /* Alle waarden */
        for (int i = min; i <= max; i++) {
            *bitmask |= (1ULL << i);
        }
        return 0;
    }

    char *field_copy = strdup(field);
    if (!field_copy) return -1;

    char *saveptr1;
    char *token = strtok_r(field_copy, ",", &saveptr1);

    while (token) {
        int step = 1;
        char *slash = strchr(token, '/');
        if (slash) {
            *slash = '\0';
            step = atoi(slash + 1);
            if (step <= 0) {
                free(field_copy);
                return -1;
            }
        }

        char *dash = strchr(token, '-');
        if (dash) {
            /* Range */
            *dash = '\0';
            int start = atoi(token);
            int end = atoi(dash + 1);

            /* Handle * in range context (shouldn't happen normally) */
            if (token[0] == '*') start = min;

            if (start < min || start > max || end < min || end > max || start > end) {
                free(field_copy);
                return -1;
            }

            for (int i = start; i <= end; i += step) {
                *bitmask |= (1ULL << i);
            }
        } else if (token[0] == '*') {
            /* wildcard with step */
            for (int i = min; i <= max; i += step) {
                *bitmask |= (1ULL << i);
            }
        } else {
            /* Enkele waarde */
            int val = atoi(token);
            if (val < min || val > max) {
                free(field_copy);
                return -1;
            }
            *bitmask |= (1ULL << val);
        }

        token = strtok_r(NULL, ",", &saveptr1);
    }

    free(field_copy);
    return 0;
}

/* Parse de volledige cron expressie */
static int parse_cron_expr(const char *expr, CronExpr *cron) {
    char *expr_copy = strdup(expr);
    if (!expr_copy) return -1;

    char *fields[5];
    char *saveptr;
    int count = 0;

    char *token = strtok_r(expr_copy, " \t", &saveptr);
    while (token && count < 5) {
        fields[count++] = token;
        token = strtok_r(NULL, " \t", &saveptr);
    }

    if (count != 5) {
        free(expr_copy);
        PyErr_SetString(PyExc_ValueError, "Cron expression must have exactly 5 fields");
        return -1;
    }

    uint64_t temp;

    /* Minuten (0-59) */
    if (parse_field(fields[0], &temp, 0, 59) != 0) {
        free(expr_copy);
        PyErr_SetString(PyExc_ValueError, "Invalid minute field in cron expression");
        return -1;
    }
    cron->minutes = temp;

    /* Uren (0-23) */
    if (parse_field(fields[1], &temp, 0, 23) != 0) {
        free(expr_copy);
        PyErr_SetString(PyExc_ValueError, "Invalid hour field in cron expression");
        return -1;
    }
    cron->hours = (uint32_t)temp;

    /* Dagen (1-31) */
    cron->day_is_wildcard = (strcmp(fields[2], "*") == 0);
    if (parse_field(fields[2], &temp, 1, 31) != 0) {
        free(expr_copy);
        PyErr_SetString(PyExc_ValueError, "Invalid day field in cron expression");
        return -1;
    }
    cron->days = (uint32_t)temp;

    /* Maanden (1-12) */
    if (parse_field(fields[3], &temp, 1, 12) != 0) {
        free(expr_copy);
        PyErr_SetString(PyExc_ValueError, "Invalid month field in cron expression");
        return -1;
    }
    cron->months = (uint16_t)temp;

    /* Weekdagen (0-6, 0=zondag) */
    cron->weekday_is_wildcard = (strcmp(fields[4], "*") == 0);
    if (parse_field(fields[4], &temp, 0, 6) != 0) {
        /* Probeer ook 7 als zondag */
        if (parse_field(fields[4], &temp, 0, 7) != 0) {
            free(expr_copy);
            PyErr_SetString(PyExc_ValueError, "Invalid weekday field in cron expression");
            return -1;
        }
        /* Converteer 7 naar 0 (beide zijn zondag) */
        if (temp & (1ULL << 7)) {
            temp |= 1;
            temp &= ~(1ULL << 7);
        }
    }
    cron->weekdays = (uint8_t)temp;

    free(expr_copy);
    return 0;
}

/* Vind de volgende geldige datetime */
static int find_next(CronExpr *cron, int *year, int *month, int *day,
                     int *hour, int *minute) {
    /* Start vanaf de volgende minuut */
    (*minute)++;
    if (*minute > 59) {
        *minute = 0;
        (*hour)++;
    }
    if (*hour > 23) {
        *hour = 0;
        (*day)++;
    }

    int max_iterations = 366 * 24 * 60 + 1; /* Max 1 jaar + 1 dag zoeken */
    int iterations = 0;

    while (iterations++ < max_iterations) {
        /* Check maand overflow */
        int dim = get_days_in_month(*year, *month);
        if (*day > dim) {
            *day = 1;
            (*month)++;
            if (*month > 12) {
                *month = 1;
                (*year)++;
            }
            *hour = 0;
            *minute = 0;
            continue;
        }

        /* Check maand */
        if (!(cron->months & (1 << *month))) {
            /* Naar volgende maand */
            *day = 1;
            (*month)++;
            if (*month > 12) {
                *month = 1;
                (*year)++;
            }
            *hour = 0;
            *minute = 0;
            continue;
        }

        /* Check dag van de maand EN dag van de week */
        int weekday = get_weekday(*year, *month, *day);
        bool day_ok = (cron->days & (1UL << *day)) != 0;
        bool weekday_ok = (cron->weekdays & (1 << weekday)) != 0;

        /* Standaard cron semantiek:
           - Als day = * en weekday = *: elke dag is OK
           - Als day = * en weekday != *: alleen weekday checken
           - Als day != * en weekday = *: alleen day checken
           - Als day != * en weekday != *: OK als EEN van beide matcht (OR) */
        bool day_match;
        if (cron->day_is_wildcard && cron->weekday_is_wildcard) {
            day_match = true;
        } else if (cron->day_is_wildcard) {
            day_match = weekday_ok;
        } else if (cron->weekday_is_wildcard) {
            day_match = day_ok;
        } else {
            day_match = day_ok || weekday_ok;
        }

        if (!day_match) {
            (*day)++;
            *hour = 0;
            *minute = 0;
            continue;
        }

        /* Check uur */
        if (!(cron->hours & (1UL << *hour))) {
            /* Zoek volgend uur */
            int found = 0;
            for (int h = *hour + 1; h <= 23; h++) {
                if (cron->hours & (1UL << h)) {
                    *hour = h;
                    *minute = 0;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                /* Naar volgende dag */
                (*day)++;
                *hour = 0;
                *minute = 0;
            }
            continue;
        }

        /* Check minuut */
        if (!(cron->minutes & (1ULL << *minute))) {
            /* Zoek volgende minuut */
            int found = 0;
            for (int m = *minute + 1; m <= 59; m++) {
                if (cron->minutes & (1ULL << m)) {
                    *minute = m;
                    found = 1;
                    break;
                }
            }
            if (!found) {
                /* Naar volgend uur */
                (*hour)++;
                *minute = 0;
            }
            continue;
        }

        /* Alle checks OK! */
        return 0;
    }

    PyErr_SetString(PyExc_ValueError, "Could not find next datetime within search limit");
    return -1;
}

/* Python functie: get_next_datetime(cron_expr, dt) */
static PyObject* cronext_get_next_datetime(PyObject *self, PyObject *args) {
    const char *cron_expr;
    PyObject *dt_obj;

    if (!PyArg_ParseTuple(args, "sO", &cron_expr, &dt_obj)) {
        return NULL;
    }

    /* Check of dt_obj een datetime is */
    if (!PyDateTime_Check(dt_obj)) {
        PyErr_SetString(PyExc_TypeError, "Second argument must be a datetime object");
        return NULL;
    }

    /* Haal datetime componenten op */
    int year = PyDateTime_GET_YEAR(dt_obj);
    int month = PyDateTime_GET_MONTH(dt_obj);
    int day = PyDateTime_GET_DAY(dt_obj);
    int hour = PyDateTime_DATE_GET_HOUR(dt_obj);
    int minute = PyDateTime_DATE_GET_MINUTE(dt_obj);

    /* Parse cron expressie */
    CronExpr cron;
    if (parse_cron_expr(cron_expr, &cron) != 0) {
        return NULL; /* Error already set */
    }

    /* Vind volgende datetime */
    if (find_next(&cron, &year, &month, &day, &hour, &minute) != 0) {
        return NULL; /* Error already set */
    }

    /* Maak nieuw datetime object */
    PyObject *result = PyDateTime_FromDateAndTime(year, month, day, hour, minute, 0, 0);
    return result;
}

/* Module methode definitie */
static PyMethodDef CronextMethods[] = {
    {"get_next_datetime", cronext_get_next_datetime, METH_VARARGS,
     "Get the next scheduled datetime for a cron expression.\n\n"
     "Args:\n"
     "    cron_expr (str): A cron expression with 5 fields (minute, hour, day, month, weekday)\n"
     "    dt (datetime): The reference datetime to start from\n\n"
     "Returns:\n"
     "    datetime: The next scheduled datetime after the given datetime\n\n"
     "Example:\n"
     "    >>> from datetime import datetime\n"
     "    >>> import cronext\n"
     "    >>> cronext.get_next_datetime('0 9 * * 1-5', datetime(2024, 1, 1, 8, 0))\n"
     "    datetime.datetime(2024, 1, 1, 9, 0)"},
    {NULL, NULL, 0, NULL}
};

/* Module definitie */
static struct PyModuleDef cronextmodule = {
    PyModuleDef_HEAD_INIT,
    "cronext",
    "A C extension module for calculating the next scheduled datetime from a cron expression.",
    -1,
    CronextMethods
};

/* Module initialisatie */
PyMODINIT_FUNC PyInit_cronext(void) {
    PyDateTime_IMPORT;
    return PyModule_Create(&cronextmodule);
}
