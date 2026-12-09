#include "school.h"

void etudiant_format_summary(const char *etudiant_id, char *out_buf, size_t buf_size) {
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
                       "Module | Note  | Date/Time        | Duree | Justifiee\r\n"
                       "-------+-------+------------------+-------+----------\r\n");

    while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "NOTE") == 0 && strcmp(cols[1], etudiant_id) == 0) {
            offset += snprintf(out_buf + offset, buf_size - offset,
                               "%-6.6s | %-5.5s | %-16.16s | %-5.5s | %-9.9s\r\n",
                               cols[2], cols[3], "-", "-", "-");
        }
    }

    rewind(fp);
    line_no = 0;
    while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "ABSENCE") == 0 && strcmp(cols[1], etudiant_id) == 0) {
            offset += snprintf(out_buf + offset, buf_size - offset,
                               "%-6.6s | %-5.5s | %-16.16s | %-4sh | %-9.9s\r\n",
                               cols[2], "-", cols[3], cols[4], atoi(cols[5]) ? "Oui" : "Non");
        }
    }

    fclose(fp);
}

void etudiant_format_recommendations(const char *etudiant_id, char *out_buf, size_t buf_size) {
    out_buf[0] = '\0';
    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) {
        snprintf(out_buf, buf_size, "Error: Could not open database.csv");
        return;
    }

    char line[MAX_LINE];
    int line_no = 0;
    int total_absence_hours = 0;
    size_t offset = 0;

    offset += snprintf(out_buf + offset, buf_size - offset,
                       "Module | Metric | Recommendation\r\n"
                       "-------+--------+------------------------------------------------\r\n");

    while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], "NOTE") == 0 && strcmp(cols[1], etudiant_id) == 0) {
            double note = atof(cols[3]);
            if (note < 10.0) {
                offset += snprintf(out_buf + offset, buf_size - offset,
                                   "%-6.6s | %-6.2f | Urgent: review core lessons and exercises\r\n",
                                   cols[2], note);
            } else if (note < 12.0) {
                offset += snprintf(out_buf + offset, buf_size - offset,
                                   "%-6.6s | %-6.2f | Reinforce: practice past exams and labs\r\n",
                                   cols[2], note);
            }
        } else if (strcmp(cols[0], "ABSENCE") == 0 && strcmp(cols[1], etudiant_id) == 0) {
            total_absence_hours += atoi(cols[4]);
        }
    }

    if (total_absence_hours >= 4 && offset < buf_size - 1) {
        offset += snprintf(out_buf + offset, buf_size - offset,
                           "ALL    | %4dh  | Attendance: catch up on missed sessions\r\n",
                           total_absence_hours);
    }

    fclose(fp);
}
