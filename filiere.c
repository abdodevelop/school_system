#include "school.h"

void filiere_add(const Filiere *f) {
    char count_buf[32];
    snprintf(count_buf, sizeof(count_buf), "%d", f->student_count);
    const char *row[MAX_COLS] = {
        "FILIERE", f->id, f->nom, f->chef_filiere, count_buf, "", "", "", ""
    };
    db_append_row(row);
}

int filiere_update_student_count(const char *filiere_id, int delta) {
    FILE *fp = fopen(DB_PATH, "r");
    FILE *tmp = fopen("database.tmp", "w");
    if (!fp || !tmp) {
        if (fp) fclose(fp);
        if (tmp) fclose(tmp);
        return 0;
    }

    char line[MAX_LINE];
    int line_no = 0, updated = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (line_no++ == 0) {
            fputs(line, tmp);
            continue;
        }
        char raw[MAX_LINE];
        snprintf(raw, sizeof(raw), "%s", line);

        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], "FILIERE") == 0 && strcmp(cols[1], filiere_id) == 0) {
            int next_count = atoi(cols[4]) + delta;
            if (next_count < 0) next_count = 0;
            fprintf(tmp, "FILIERE,%s,%s,%s,%d,,,,\n",
                    cols[1], cols[2], cols[3], next_count);
            updated = 1;
        } else {
            fputs(raw, tmp);
        }
    }

    fclose(fp);
    fclose(tmp);
    remove(DB_PATH);
    rename("database.tmp", DB_PATH);
    return updated;
}

void filiere_format_all(char *out_buf, size_t buf_size) {
    out_buf[0] = '\0';
    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) {
        snprintf(out_buf, buf_size, "Error: Could not open database.csv");
        return;
    }

    char line[MAX_LINE];
    int line_no = 0;
    size_t offset = 0;
    offset += snprintf(out_buf + offset, buf_size - offset,
                       "ID     | Filiere Name                                      | Chef         | Students\r\n"
                       "-------+---------------------------------------------------+--------------+---------\r\n");

    while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "FILIERE") == 0) {
            offset += snprintf(out_buf + offset, buf_size - offset,
                               "%-6s | %-49.49s | %-12.12s | %d\r\n",
                               cols[1], cols[2], cols[3], atoi(cols[4]));
        }
    }
    fclose(fp);
}

void filiere_format_edt(const char *filiere_id, char *out_buf, size_t buf_size) {
    out_buf[0] = '\0';
    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) {
        snprintf(out_buf, buf_size, "Error: Could not open database.csv");
        return;
    }

    char line[MAX_LINE];
    int line_no = 0, found = 0;
    size_t offset = 0;
    offset += snprintf(out_buf + offset, buf_size - offset,
                       "Jour       | Creneau     | Module | Prof | Salle\r\n"
                       "-----------+-------------+--------+------+---------\r\n");

    while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "EDT") == 0 && strcmp(cols[1], filiere_id) == 0) {
            offset += snprintf(out_buf + offset, buf_size - offset,
                               "%-10.10s | %-11.11s | %-6.6s | %-4.4s | %-9.9s\r\n",
                               cols[4], cols[5], cols[2], cols[3], cols[6]);
            found = 1;
        }
    }
    if (!found && offset < buf_size - 1) {
        snprintf(out_buf + offset, buf_size - offset, "No EDT entries found for filiere %s.\r\n", filiere_id);
    }
    fclose(fp);
}
