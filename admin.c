#include "school.h"

void admin_add_enseignant(const char *id, const char *nom, const char *prenom,
                          const char *specialite, const char *password) {
    const char *row[MAX_COLS] = {
        "ENSEIGNANT", id, nom, prenom, specialite, password, "", "", ""
    };
    db_append_row(row);
}

void admin_add_etudiant(const char *id, const char *nom, const char *prenom,
                        const char *password, const char *filiere_id) {
    const char *row[MAX_COLS] = {
        "ETUDIANT", id, nom, prenom, password, filiere_id, "", "", ""
    };
    if (db_append_row(row)) {
        filiere_update_student_count(filiere_id, 1);
    }
}

void admin_add_edt(const char *filiere_id, const char *module_id, const char *enseignant_id,
                   const char *jour, const char *creneau, const char *salle) {
    const char *row[MAX_COLS] = {
        "EDT", filiere_id, module_id, enseignant_id, jour, creneau, salle, "", ""
    };
    db_append_row(row);
}

int admin_delete_record(const char *record_type, const char *id) {
    FILE *fp = fopen(DB_PATH, "r");
    FILE *tmp = fopen("database.tmp", "w");
    if (!fp || !tmp) {
        if (fp) fclose(fp);
        if (tmp) fclose(tmp);
        return 0;
    }

    char line[MAX_LINE];
    int line_no = 0, deleted = 0;
    char deleted_filiere[MAX_STR] = "";

    while (fgets(line, sizeof(line), fp)) {
        if (line_no++ == 0) {
            fputs(line, tmp);
            continue;
        }
        char raw[MAX_LINE];
        snprintf(raw, sizeof(raw), "%s", line);

        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], record_type) == 0 && strcmp(cols[1], id) == 0) {
            deleted = 1;
            if (strcmp(record_type, "ETUDIANT") == 0) {
                snprintf(deleted_filiere, sizeof(deleted_filiere), "%s", cols[5]);
            }
        } else {
            fputs(raw, tmp);
        }
    }

    fclose(fp);
    fclose(tmp);
    remove(DB_PATH);
    rename("database.tmp", DB_PATH);

    if (deleted && deleted_filiere[0] != '\0') {
        filiere_update_student_count(deleted_filiere, -1);
    }
    return deleted;
}

int admin_modify_etudiant(const char *id, const char *nom, const char *prenom,
                           const char *password, const char *filiere_id) {
    FILE *fp = fopen(DB_PATH, "r");
    FILE *tmp = fopen("database.tmp", "w");
    if (!fp || !tmp) {
        if (fp) fclose(fp);
        if (tmp) fclose(tmp);
        return 0;
    }

    char line[MAX_LINE];
    int line_no = 0, updated = 0;
    char old_fid[MAX_STR] = "", new_fid[MAX_STR] = "";

    while (fgets(line, sizeof(line), fp)) {
        if (line_no++ == 0) { fputs(line, tmp); continue; }
        char raw[MAX_LINE];
        snprintf(raw, sizeof(raw), "%s", line);
        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], "ETUDIANT") == 0 && strcmp(cols[1], id) == 0) {
            snprintf(old_fid, sizeof(old_fid), "%s", cols[5]);
            const char *f_nom = strlen(nom) ? nom : cols[2];
            const char *f_pre = strlen(prenom) ? prenom : cols[3];
            const char *f_pwd = strlen(password) ? password : cols[4];
            const char *f_fid = strlen(filiere_id) ? filiere_id : cols[5];
            snprintf(new_fid, sizeof(new_fid), "%s", f_fid);
            fprintf(tmp, "ETUDIANT,%s,%s,%s,%s,%s,,,\n", id, f_nom, f_pre, f_pwd, f_fid);
            updated = 1;
        } else {
            fputs(raw, tmp);
        }
    }

    fclose(fp);
    fclose(tmp);
    remove(DB_PATH);
    rename("database.tmp", DB_PATH);

    if (updated && strcmp(old_fid, new_fid) != 0) {
        filiere_update_student_count(old_fid, -1);
        filiere_update_student_count(new_fid, 1);
    }
    return updated;
}

int admin_modify_enseignant(const char *id, const char *nom, const char *prenom,
                             const char *specialite, const char *password) {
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
        if (line_no++ == 0) { fputs(line, tmp); continue; }
        char raw[MAX_LINE];
        snprintf(raw, sizeof(raw), "%s", line);
        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], "ENSEIGNANT") == 0 && strcmp(cols[1], id) == 0) {
            fprintf(tmp, "ENSEIGNANT,%s,%s,%s,%s,%s,,,\n",
                    id,
                    strlen(nom) ? nom : cols[2],
                    strlen(prenom) ? prenom : cols[3],
                    strlen(specialite) ? specialite : cols[4],
                    strlen(password) ? password : cols[5]);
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

int admin_modify_filiere(const char *id, const char *nom, const char *chef_filiere) {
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
        if (line_no++ == 0) { fputs(line, tmp); continue; }
        char raw[MAX_LINE];
        snprintf(raw, sizeof(raw), "%s", line);
        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], "FILIERE") == 0 && strcmp(cols[1], id) == 0) {
            fprintf(tmp, "FILIERE,%s,%s,%s,%s,,,,\n",
                    id,
                    strlen(nom) ? nom : cols[2],
                    strlen(chef_filiere) ? chef_filiere : cols[3],
                    cols[4]);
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

int admin_modify_module(const char *id, const char *nom_module,
                         const char *filiere_id, const char *enseignant_id) {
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
        if (line_no++ == 0) { fputs(line, tmp); continue; }
        char raw[MAX_LINE];
        snprintf(raw, sizeof(raw), "%s", line);
        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], "MODULE") == 0 && strcmp(cols[1], id) == 0) {
            fprintf(tmp, "MODULE,%s,%s,%s,%s,,,,\n",
                    id,
                    strlen(nom_module) ? nom_module : cols[2],
                    strlen(filiere_id) ? filiere_id : cols[3],
                    strlen(enseignant_id) ? enseignant_id : cols[4]);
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
