#include "school.h"

void trim_newline(char *str) {
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
        str[--len] = '\0';
    }
}

int split_csv_row(char *line, char *out_cols[MAX_COLS]) {
    trim_newline(line);
    int col = 0;
    char *cursor = line;

    while (col < MAX_COLS) {
        out_cols[col++] = cursor;
        char *comma = strchr(cursor, ',');
        if (!comma) break;
        *comma = '\0';
        cursor = comma + 1;
    }
    while (col < MAX_COLS) {
        out_cols[col++] = "";
    }
    return 1;
}

int db_append_row(const char *fields[MAX_COLS]) {
    FILE *fp = fopen(DB_PATH, "a");
    if (!fp) return 0;
    for (int i = 0; i < MAX_COLS; i++) {
        fputs(fields[i] ? fields[i] : "", fp);
        if (i < MAX_COLS - 1) fputc(',', fp);
    }
    fputc('\n', fp);
    fclose(fp);
    return 1;
}

int db_authenticate_auto(const char *id, const char *password, Session *out) {
    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) return 0;

    char line[MAX_LINE];
    int line_no = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (line_no++ == 0) continue;
        if (line[0] == '\0' || line[0] == '\n') continue;

        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[1], id) != 0) continue;

        if (strcmp(cols[0], "ADMIN") == 0 && strcmp(cols[4], password) == 0) {
            out->role = ROLE_ADMIN;
            snprintf(out->id, MAX_STR, "%s", cols[1]);
            snprintf(out->nom, MAX_STR, "%s", cols[2]);
            snprintf(out->prenom, MAX_STR, "%s", cols[3]);
            out->filiere_id[0] = '\0';
            fclose(fp);
            return 1;
        }
        if (strcmp(cols[0], "ENSEIGNANT") == 0 && strcmp(cols[5], password) == 0) {
            out->role = ROLE_ENSEIGNANT;
            snprintf(out->id, MAX_STR, "%s", cols[1]);
            snprintf(out->nom, MAX_STR, "%s", cols[2]);
            snprintf(out->prenom, MAX_STR, "%s", cols[3]);
            out->filiere_id[0] = '\0';
            fclose(fp);
            return 1;
        }
        if (strcmp(cols[0], "ETUDIANT") == 0 && strcmp(cols[4], password) == 0) {
            out->role = ROLE_ETUDIANT;
            snprintf(out->id, MAX_STR, "%s", cols[1]);
            snprintf(out->nom, MAX_STR, "%s", cols[2]);
            snprintf(out->prenom, MAX_STR, "%s", cols[3]);
            snprintf(out->filiere_id, MAX_STR, "%s", cols[5]);
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);
    return 0;
}

int main(int argc, char **argv) {
    return school_ui_main(argc, argv);
}
