#include "school.h"

void module_add(const Module *m) {
    const char *row[MAX_COLS] = {
        "MODULE", m->id, m->nom_module, m->filiere_id, m->enseignant_id, "", "", "", ""
    };
    db_append_row(row);
}

void module_format_all(char *out_buf, size_t buf_size) {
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
                       "ID     | Module Name                          | Filiere | Prof\r\n"
                       "-------+--------------------------------------+---------+-----\r\n");

    while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "MODULE") == 0) {
            offset += snprintf(out_buf + offset, buf_size - offset,
                               "%-6s | %-36.36s | %-7.7s | %-5.5s\r\n",
                               cols[1], cols[2], cols[3], cols[4]);
        }
    }
    fclose(fp);
}
