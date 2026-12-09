#include "school.h"

int enseignant_record_note(const char *etudiant_id, const char *module_id, double valeur) {
    char note_buf[32];
    snprintf(note_buf, sizeof(note_buf), "%.2f", valeur);
    const char *row[MAX_COLS] = {
        "NOTE", etudiant_id, module_id, note_buf, "", "", "", "", ""
    };
    return db_append_row(row);
}

int enseignant_record_absence(const char *etudiant_id, const char *module_id,
                              const char *date, int duree_heures, int justifiee) {
    char dur_buf[16], just_buf[8];
    snprintf(dur_buf, sizeof(dur_buf), "%d", duree_heures);
    snprintf(just_buf, sizeof(just_buf), "%d", justifiee ? 1 : 0);
    const char *row[MAX_COLS] = {
        "ABSENCE", etudiant_id, module_id, date, dur_buf, just_buf, "", "", ""
    };
    return db_append_row(row);
}

void enseignant_format_students(const char *enseignant_id, char *out_buf, size_t buf_size) {
    out_buf[0] = '\0';
    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) {
        snprintf(out_buf, buf_size, "Error: Could not open database.csv");
        return;
    }

    char mod_ids[32][MAX_STR];
    char mod_names[32][MAX_STR];
    char mod_filieres[32][MAX_STR];
    int mod_count = 0;

    char line[MAX_LINE];
    int line_no = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "MODULE") == 0 && strcmp(cols[4], enseignant_id) == 0 && mod_count < 32) {
            snprintf(mod_ids[mod_count], MAX_STR, "%s", cols[1]);
            snprintf(mod_names[mod_count], MAX_STR, "%s", cols[2]);
            snprintf(mod_filieres[mod_count], MAX_STR, "%s", cols[3]);
            mod_count++;
        }
    }

    size_t offset = 0;
    if (mod_count == 0) {
        snprintf(out_buf, buf_size, "No students assigned to %s.\r\n", enseignant_id);
        fclose(fp);
        return;
    }

    offset += snprintf(out_buf + offset, buf_size - offset,
                       "Student | Nom            | Prenom       | Filiere | Presence      | Note\r\n"
                       "--------+----------------+--------------+---------+---------------+----------\r\n");

    for (int m = 0; m < mod_count && offset < buf_size - 1; m++) {
        rewind(fp);
        line_no = 0;

        while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
            if (line_no++ == 0) continue;
            char *cols[MAX_COLS];
            split_csv_row(line, cols);

            if (strcmp(cols[0], "ETUDIANT") == 0 && strcmp(cols[5], mod_filieres[m]) == 0) {
                char sid[MAX_STR], snom[MAX_STR], sprenom[MAX_STR];
                snprintf(sid, MAX_STR, "%s", cols[1]);
                snprintf(snom, MAX_STR, "%s", cols[2]);
                snprintf(sprenom, MAX_STR, "%s", cols[3]);

                long pos = ftell(fp);
                rewind(fp);
                int sub_line = 0;
                char note_str[32] = "No Note";
                int abs_hours = 0;
                char line2[MAX_LINE];

                while (fgets(line2, sizeof(line2), fp)) {
                    if (sub_line++ == 0) continue;
                    char *c2[MAX_COLS];
                    split_csv_row(line2, c2);
                    if (strcmp(c2[0], "NOTE") == 0 &&
                        strcmp(c2[1], sid) == 0 &&
                        strcmp(c2[2], mod_ids[m]) == 0) {
                        snprintf(note_str, sizeof(note_str), "%s/20", c2[3]);
                    } else if (strcmp(c2[0], "ABSENCE") == 0 &&
                               strcmp(c2[1], sid) == 0 &&
                               strcmp(c2[2], mod_ids[m]) == 0) {
                        abs_hours += atoi(c2[4]);
                    }
                }
                fseek(fp, pos, SEEK_SET);

                char status_str[32];
                if (abs_hours > 0) {
                    snprintf(status_str, sizeof(status_str), "Absent (%dh)", abs_hours);
                } else {
                    snprintf(status_str, sizeof(status_str), "Present");
                }

                offset += snprintf(out_buf + offset, buf_size - offset,
                                   "%-7.7s | %-14.14s | %-12.12s | %-7.7s | %-13.13s | %-8.8s\r\n",
                                   sid, snom, sprenom, mod_filieres[m], status_str, note_str);
            }
        }
    }

    fclose(fp);
}

typedef struct {
    char id[MAX_STR];
    char filiere_id[MAX_STR];
} TeacherModuleRef;

typedef struct {
    char id[MAX_STR];
    char nom[MAX_STR];
    char prenom[MAX_STR];
    char filiere_id[MAX_STR];
} TeacherStudentRef;

static int teacher_load_context(const char *enseignant_id,
                               TeacherModuleRef modules[], int module_capacity,
                               TeacherStudentRef students[], int student_capacity) {
    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) return -1;

    int module_count = 0, student_count = 0;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), fp)) {
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "MODULE") == 0 &&
            strcmp(cols[4], enseignant_id) == 0 &&
            module_count < module_capacity) {
            snprintf(modules[module_count].id, MAX_STR, "%s", cols[1]);
            snprintf(modules[module_count].filiere_id, MAX_STR, "%s", cols[3]);
            module_count++;
        } else if (strcmp(cols[0], "ETUDIANT") == 0 &&
                   student_count < student_capacity) {
            snprintf(students[student_count].id, MAX_STR, "%s", cols[1]);
            snprintf(students[student_count].nom, MAX_STR, "%s", cols[2]);
            snprintf(students[student_count].prenom, MAX_STR, "%s", cols[3]);
            snprintf(students[student_count].filiere_id, MAX_STR, "%s", cols[5]);
            student_count++;
        }
    }

    fclose(fp);
    return module_count;
}

static int teacher_record_context_matches(const char *student_id, const char *module_id,
                                          TeacherModuleRef modules[], int module_count,
                                          TeacherStudentRef students[], int student_count,
                                          TeacherStudentRef **student_out) {
    TeacherModuleRef *module = NULL;
    for (int i = 0; i < module_count; i++) {
        if (strcmp(modules[i].id, module_id) == 0) {
            module = &modules[i];
            break;
        }
    }
    if (!module) return 0;

    for (int i = 0; i < student_count; i++) {
        if (strcmp(students[i].id, student_id) == 0 &&
            strcmp(students[i].filiere_id, module->filiere_id) == 0) {
            if (student_out) *student_out = &students[i];
            return 1;
        }
    }
    return 0;
}

int enseignant_list_notes(const char *enseignant_id, TeacherNoteRecord records[], int capacity) {
    TeacherModuleRef modules[32];
    TeacherStudentRef students[MAX_TEACHER_RECORDS];
    int module_count = teacher_load_context(enseignant_id, modules, 32,
                                            students, MAX_TEACHER_RECORDS);
    if (module_count < 0) return -1;
    if (module_count == 0) return 0;

    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) return -1;

    int record_index = 0, result_count = 0;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), fp)) {
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "NOTE") != 0) continue;

        TeacherStudentRef *student = NULL;
        if (result_count < capacity &&
            teacher_record_context_matches(cols[1], cols[2], modules, module_count,
                                           students, MAX_TEACHER_RECORDS, &student)) {
            TeacherNoteRecord *record = &records[result_count++];
            record->record_index = record_index;
            snprintf(record->etudiant_id, sizeof(record->etudiant_id), "%s", cols[1]);
            snprintf(record->nom, sizeof(record->nom), "%s", student->nom);
            snprintf(record->prenom, sizeof(record->prenom), "%s", student->prenom);
            snprintf(record->module_id, sizeof(record->module_id), "%s", cols[2]);
            snprintf(record->valeur, sizeof(record->valeur), "%s", cols[3]);
        }
        record_index++;
    }
    fclose(fp);
    return result_count;
}

int enseignant_list_absences(const char *enseignant_id,
                             TeacherAbsenceRecord records[], int capacity) {
    TeacherModuleRef modules[32];
    TeacherStudentRef students[MAX_TEACHER_RECORDS];
    int module_count = teacher_load_context(enseignant_id, modules, 32,
                                            students, MAX_TEACHER_RECORDS);
    if (module_count < 0) return -1;
    if (module_count == 0) return 0;

    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) return -1;

    int record_index = 0, result_count = 0;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), fp)) {
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], "ABSENCE") != 0) continue;

        TeacherStudentRef *student = NULL;
        if (result_count < capacity &&
            teacher_record_context_matches(cols[1], cols[2], modules, module_count,
                                           students, MAX_TEACHER_RECORDS, &student)) {
            TeacherAbsenceRecord *record = &records[result_count++];
            record->record_index = record_index;
            snprintf(record->etudiant_id, sizeof(record->etudiant_id), "%s", cols[1]);
            snprintf(record->nom, sizeof(record->nom), "%s", student->nom);
            snprintf(record->prenom, sizeof(record->prenom), "%s", student->prenom);
            snprintf(record->module_id, sizeof(record->module_id), "%s", cols[2]);
            snprintf(record->date, sizeof(record->date), "%s", cols[3]);
            snprintf(record->duree, sizeof(record->duree), "%s", cols[4]);
            snprintf(record->justifiee, sizeof(record->justifiee), "%s", cols[5]);
        }
        record_index++;
    }
    fclose(fp);
    return result_count;
}

static int enseignant_replace_record(const char *type, int record_index,
                                     const char *etudiant_id, const char *module_id,
                                     const char *expected_date, const char *new_date,
                                     const char *value1, const char *value2) {
    FILE *fp = fopen(DB_PATH, "r");
    FILE *tmp = fopen("database.tmp", "w");
    if (!fp || !tmp) {
        if (fp) fclose(fp);
        if (tmp) fclose(tmp);
        return 0;
    }

    int type_index = 0, updated = 0;
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), fp)) {
        char raw[MAX_LINE];
        snprintf(raw, sizeof(raw), "%s", line);
        char *cols[MAX_COLS];
        split_csv_row(line, cols);

        if (strcmp(cols[0], type) == 0) {
            if (type_index == record_index &&
                strcmp(cols[1], etudiant_id) == 0 &&
                strcmp(cols[2], module_id) == 0) {
                if (strcmp(type, "NOTE") == 0) {
                    fprintf(tmp, "NOTE,%s,%s,%s,,,,,\n",
                            etudiant_id, module_id, value1);
                } else if (expected_date && strcmp(cols[3], expected_date) == 0) {
                    fprintf(tmp, "ABSENCE,%s,%s,%s,%s,%s,,,\n",
                            etudiant_id, module_id, new_date, value1, value2);
                } else {
                    fputs(raw, tmp);
                    type_index++;
                    continue;
                }
                updated = 1;
            } else {
                fputs(raw, tmp);
            }
            type_index++;
        } else {
            fputs(raw, tmp);
        }
    }

    int write_ok = !ferror(fp) && !ferror(tmp);
    if (fclose(fp) != 0) write_ok = 0;
    if (fclose(tmp) != 0) write_ok = 0;
    if (!write_ok || !updated) {
        remove("database.tmp");
        return 0;
    }

    remove("database.bak");
    if (rename(DB_PATH, "database.bak") != 0) {
        remove("database.tmp");
        return 0;
    }
    if (rename("database.tmp", DB_PATH) != 0) {
        rename("database.bak", DB_PATH);
        remove("database.tmp");
        return 0;
    }
    remove("database.bak");
    return 1;
}

int enseignant_update_note(int record_index, const char *etudiant_id,
                           const char *module_id, double valeur) {
    char note[32];
    snprintf(note, sizeof(note), "%.2f", valeur);
    return enseignant_replace_record("NOTE", record_index, etudiant_id, module_id,
                                     NULL, NULL, note, NULL);
}

int enseignant_update_absence(int record_index, const char *etudiant_id,
                              const char *module_id, const char *expected_date,
                              const char *new_date, int duree_heures, int justifiee) {
    char duration[16], justified[8];
    snprintf(duration, sizeof(duration), "%d", duree_heures);
    snprintf(justified, sizeof(justified), "%d", justifiee ? 1 : 0);
    return enseignant_replace_record("ABSENCE", record_index, etudiant_id, module_id,
                                     expected_date, new_date, duration, justified);
}
