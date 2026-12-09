#include <gtk/gtk.h>
#include "school.h"

#define MAX_GRID_ROWS 128
#define MAX_GRID_COLS 10

enum {
    ENTITY_STUDENT = 1,
    ENTITY_TEACHER,
    ENTITY_FILIERE,
    ENTITY_MODULE
};

typedef struct {
    int col_count;
    int row_count;
    char headers[MAX_GRID_COLS][64];
    char cells[MAX_GRID_ROWS][MAX_GRID_COLS][96];
} GridData;

typedef struct {
    GtkWidget *root;
    GtkWidget *header;
    GtkWidget *rows;
    GridData data;
} TableView;

typedef struct {
    GtkApplication *app;
    GtkWidget *window;
    GtkWidget *maximize_button;
    GtkWidget *status;
    Session session;

    TableView admin_table;
    TableView teacher_notes_table;
    TableView teacher_absences_table;
    TableView student_table;
    GtkWidget *teacher_records_notebook;
    GtkWidget *teacher_edit_button;
    GtkWidget *teacher_note_save_button;
    GtkWidget *teacher_absence_save_button;
    GtkWidget *admin_notebook;
    GtkWidget *admin_view_buttons[4];
    GtkWidget *admin_form_buttons[4];
    GtkWidget *admin_edit_button;
    GtkWidget *admin_delete_button;
    GtkWidget *admin_fields[4][5];
    GtkWidget *schedule_fields[7];
    GtkWidget *schedule_date_popover;
    GtkWidget *schedule_calendar;
    GtkWidget *admin_password_fields[2];
    GtkWidget *login_id;
    GtkWidget *login_password;
    GtkWidget *teacher_note_fields[3];
    GtkWidget *teacher_absence_fields[5];
    GtkWidget *teacher_absence_justified;
    TeacherNoteRecord teacher_notes[MAX_TEACHER_RECORDS];
    TeacherAbsenceRecord teacher_absences[MAX_TEACHER_RECORDS];
    int teacher_note_count;
    int teacher_absence_count;
    int teacher_editing_kind;
    int teacher_editing_record_index;
    char teacher_editing_student_id[MAX_STR];
    char teacher_editing_module_id[MAX_STR];
    char teacher_editing_old_date[64];
    int admin_table_kind;
    int editing;
} AppState;

typedef struct {
    AppState *state;
    char type[16];
    char id[MAX_STR];
    GtkWidget *dialog;
} DeleteRequest;

static void db_format_users_by_type(const char *type, char *out_buf, size_t buf_size);
static void show_login_screen(AppState *state);
static void show_admin_screen(AppState *state);
static void show_teacher_screen(AppState *state);
static void show_student_screen(AppState *state);
static void on_logout_clicked(GtkButton *button, gpointer user_data);
static GtkWidget *make_button(const char *text, const char *css_class);
static void on_minimize_window_clicked(GtkButton *button, gpointer user_data);
static void on_maximize_window_clicked(GtkButton *button, gpointer user_data);
static void on_close_window_clicked(GtkButton *button, gpointer user_data);

static void set_status(AppState *state, const char *message) {
    if (state->status) gtk_label_set_text(GTK_LABEL(state->status), message);
}

static void show_message(AppState *state, const char *title, const char *message) {
    GtkWidget *dialog = gtk_window_new();
    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    GtkWidget *label = gtk_label_new(message);
    GtkWidget *close = make_button("Close", "primary-button");
    gtk_window_set_title(GTK_WINDOW(dialog), title);
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(state->window));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 360, 140);
    gtk_widget_set_margin_start(content, 20);
    gtk_widget_set_margin_end(content, 20);
    gtk_widget_set_margin_top(content, 20);
    gtk_widget_set_margin_bottom(content, 20);
    gtk_label_set_wrap(GTK_LABEL(label), TRUE);
    gtk_box_append(GTK_BOX(content), label);
    gtk_box_append(GTK_BOX(content), close);
    gtk_window_set_child(GTK_WINDOW(dialog), content);
    g_signal_connect_swapped(close, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    gtk_window_present(GTK_WINDOW(dialog));
}

static GtkWidget *make_label(const char *text) {
    GtkWidget *label = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    return label;
}

static GtkWidget *make_entry(const char *placeholder, gboolean password) {
    GtkWidget *entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), placeholder);
    if (password) gtk_entry_set_visibility(GTK_ENTRY(entry), FALSE);
    gtk_widget_add_css_class(entry, "form-entry");
    return entry;
}

static GtkWidget *make_button(const char *text, const char *css_class) {
    GtkWidget *button = gtk_button_new_with_label(text);
    if (css_class) gtk_widget_add_css_class(button, css_class);
    return button;
}

static GtkWidget *page_header(AppState *state, const char *title) {
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *heading = gtk_label_new(title);
    gtk_widget_add_css_class(heading, "page-title");
    gtk_widget_set_hexpand(heading, TRUE);
    gtk_label_set_xalign(GTK_LABEL(heading), 0.0f);
    gtk_box_append(GTK_BOX(bar), heading);
    GtkWidget *logout = make_button("Log out", "secondary-button");
    g_signal_connect(logout, "clicked", G_CALLBACK(on_logout_clicked), state);
    gtk_box_append(GTK_BOX(bar), logout);
    return bar;
}

static void set_widget_text(GtkWidget *widget, const char *text) {
    gtk_editable_set_text(GTK_EDITABLE(widget), text ? text : "");
}

static const char *get_widget_text(GtkWidget *widget) {
    return gtk_editable_get_text(GTK_EDITABLE(widget));
}

static void trim_spaces(char *text) {
    while (*text == ' ') memmove(text, text + 1, strlen(text));
    size_t length = strlen(text);
    while (length > 0 && text[length - 1] == ' ') text[--length] = '\0';
}

static gboolean is_separator(char *parts[], int count) {
    gboolean has_dash = FALSE;
    for (int i = 0; i < count; i++) {
        for (const char *p = parts[i]; *p; p++) {
            if (*p == '-') has_dash = TRUE;
            else if (*p != '+' && *p != ' ') return FALSE;
        }
    }
    return has_dash;
}

static void parse_table(const char *text, GridData *data) {
    memset(data, 0, sizeof(*data));
    char copy[8192];
    snprintf(copy, sizeof(copy), "%s", text ? text : "");

    int parsed_lines = 0;
    char *line = strtok(copy, "\n");
    while (line) {
        size_t length = strlen(line);
        if (length && line[length - 1] == '\r') line[--length] = '\0';
        if (length && strchr(line, '|')) {
            char *parts[MAX_GRID_COLS];
            int count = 0;
            char *cursor = line;
            while (count < MAX_GRID_COLS) {
                parts[count++] = cursor;
                char *separator = strchr(cursor, '|');
                if (!separator) break;
                *separator = '\0';
                cursor = separator + 1;
            }
            for (int i = 0; i < count; i++) trim_spaces(parts[i]);

            if (!is_separator(parts, count)) {
                if (parsed_lines == 0) {
                    data->col_count = count;
                    for (int i = 0; i < count; i++) {
                        snprintf(data->headers[i], sizeof(data->headers[i]), "%s", parts[i]);
                    }
                } else if (data->row_count < MAX_GRID_ROWS) {
                    for (int i = 0; i < data->col_count; i++) {
                        snprintf(data->cells[data->row_count][i],
                                 sizeof(data->cells[data->row_count][i]),
                                 "%s", i < count ? parts[i] : "");
                    }
                    data->row_count++;
                }
                parsed_lines++;
            }
        }
        line = strtok(NULL, "\n");
    }
}

static GtkWidget *make_cell_grid(const char *values[], int count, gboolean header) {
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_widget_add_css_class(grid, header ? "table-header" : "table-record");

    for (int i = 0; i < count; i++) {
        GtkWidget *cell = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(cell, header ? "table-header-cell" : "table-cell");
        gtk_widget_set_hexpand(cell, TRUE);
        GtkWidget *label = gtk_label_new(values[i]);
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
        gtk_widget_set_hexpand(label, TRUE);
        gtk_widget_set_margin_start(label, 10);
        gtk_widget_set_margin_end(label, 10);
        gtk_widget_set_margin_top(label, 8);
        gtk_widget_set_margin_bottom(label, 8);
        gtk_box_append(GTK_BOX(cell), label);
        gtk_grid_attach(GTK_GRID(grid), cell, i, 0, 1, 1);
    }
    return grid;
}

static TableView make_table_view(void) {
    TableView view = {0};
    view.root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(view.root, "data-table");
    view.header = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(view.root), view.header);

    view.rows = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(view.rows), GTK_SELECTION_SINGLE);
    gtk_widget_add_css_class(view.rows, "data-rows");
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), view.rows);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_box_append(GTK_BOX(view.root), scroll);
    return view;
}

static void remove_box_children(GtkWidget *box) {
    GtkWidget *child = gtk_widget_get_first_child(box);
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(GTK_BOX(box), child);
        child = next;
    }
}

static void table_view_load(TableView *view, const char *text) {
    parse_table(text, &view->data);
    remove_box_children(view->header);
    while (gtk_widget_get_first_child(view->rows)) {
        gtk_list_box_remove(GTK_LIST_BOX(view->rows), gtk_widget_get_first_child(view->rows));
    }

    if (view->data.col_count == 0) {
        GtkWidget *label = make_label(text && *text ? text : "No records found.");
        gtk_list_box_append(GTK_LIST_BOX(view->rows), label);
        return;
    }

    const char *header_values[MAX_GRID_COLS];
    for (int i = 0; i < view->data.col_count; i++) header_values[i] = view->data.headers[i];
    GtkWidget *header = make_cell_grid(header_values, view->data.col_count, TRUE);
    gtk_box_append(GTK_BOX(view->header), header);
    for (int r = 0; r < view->data.row_count; r++) {
        GtkWidget *row = gtk_list_box_row_new();
        const char *values[MAX_GRID_COLS];
        for (int c = 0; c < view->data.col_count; c++) values[c] = view->data.cells[r][c];
        GtkWidget *cells = make_cell_grid(values, view->data.col_count, FALSE);
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), cells);
        gtk_list_box_append(GTK_LIST_BOX(view->rows), row);
    }
    gtk_list_box_unselect_all(GTK_LIST_BOX(view->rows));
}

static int selected_table_row(TableView *view) {
    GtkListBoxRow *row = gtk_list_box_get_selected_row(GTK_LIST_BOX(view->rows));
    return row ? gtk_list_box_row_get_index(row) : -1;
}

static GtkWidget *make_status(void) {
    GtkWidget *label = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
    gtk_widget_add_css_class(label, "status-text");
    return label;
}

static GtkWidget *make_card(const char *title, GtkWidget **body_out) {
    GtkWidget *frame = gtk_frame_new(title);
    gtk_widget_add_css_class(frame, "form-card");
    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(body, 12);
    gtk_widget_set_margin_end(body, 12);
    gtk_widget_set_margin_top(body, 12);
    gtk_widget_set_margin_bottom(body, 12);
    gtk_frame_set_child(GTK_FRAME(frame), body);
    if (body_out) *body_out = body;
    return frame;
}

static GtkWidget *add_form_grid(GtkWidget *parent) {
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_box_append(GTK_BOX(parent), grid);
    return grid;
}

static GtkWidget *add_labeled_entry(GtkWidget *grid, int col, int row,
                                    const char *label, const char *placeholder,
                                    gboolean password) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_append(GTK_BOX(box), make_label(label));
    GtkWidget *entry = make_entry(placeholder, password);
    gtk_box_append(GTK_BOX(box), entry);
    gtk_grid_attach(GTK_GRID(grid), box, col, row, 1, 1);
    gtk_widget_set_hexpand(box, TRUE);
    return entry;
}

static void format_admin_table(AppState *state, char *buffer, size_t size) {
    switch (state->admin_table_kind) {
        case ENTITY_STUDENT: db_format_users_by_type("ETUDIANT", buffer, size); break;
        case ENTITY_TEACHER: db_format_users_by_type("ENSEIGNANT", buffer, size); break;
        case ENTITY_MODULE: module_format_all(buffer, size); break;
        default: filiere_format_all(buffer, size); break;
    }
}

static void refresh_admin_table(AppState *state) {
    char buffer[8192];
    format_admin_table(state, buffer, sizeof(buffer));
    table_view_load(&state->admin_table, buffer);
}

static void refresh_teacher_table(AppState *state) {
    char notes[8192], absences[8192];
    size_t notes_offset = (size_t)snprintf(notes, sizeof(notes),
        "Student | Nom            | Prenom         | Module | Note\r\n"
        "--------+----------------+----------------+--------+----------\r\n");
    size_t absences_offset = (size_t)snprintf(absences, sizeof(absences),
        "Student | Nom            | Prenom         | Module | Date/Time        | Hours | Justified\r\n"
        "--------+----------------+----------------+--------+------------------+-------+----------\r\n");

    state->teacher_note_count = enseignant_list_notes(
        state->session.id, state->teacher_notes, MAX_TEACHER_RECORDS);
    state->teacher_absence_count = enseignant_list_absences(
        state->session.id, state->teacher_absences, MAX_TEACHER_RECORDS);
    if (state->teacher_note_count < 0 || state->teacher_absence_count < 0) {
        set_status(state, "Could not read the database records.");
        return;
    }

    for (int i = 0; i < state->teacher_note_count && notes_offset < sizeof(notes) - 1; i++) {
        TeacherNoteRecord *record = &state->teacher_notes[i];
        notes_offset += (size_t)snprintf(notes + notes_offset, sizeof(notes) - notes_offset,
            "%-7.7s | %-14.14s | %-14.14s | %-6.6s | %-8.8s\r\n",
            record->etudiant_id, record->nom, record->prenom,
            record->module_id, record->valeur);
    }
    for (int i = 0; i < state->teacher_absence_count && absences_offset < sizeof(absences) - 1; i++) {
        TeacherAbsenceRecord *record = &state->teacher_absences[i];
        absences_offset += (size_t)snprintf(absences + absences_offset,
            sizeof(absences) - absences_offset,
            "%-7.7s | %-14.14s | %-14.14s | %-6.6s | %-16.16s | %-5.5s | %-9.9s\r\n",
            record->etudiant_id, record->nom, record->prenom, record->module_id,
            record->date, record->duree, atoi(record->justifiee) ? "Yes" : "No");
    }

    table_view_load(&state->teacher_notes_table, notes);
    table_view_load(&state->teacher_absences_table, absences);
}

static void set_teacher_editing(AppState *state, int kind) {
    state->teacher_editing_kind = kind;
    state->teacher_editing_record_index = -1;
    gtk_button_set_label(GTK_BUTTON(state->teacher_note_save_button),
                         kind == 1 ? "Update note" : "Save note");
    gtk_button_set_label(GTK_BUTTON(state->teacher_absence_save_button),
                         kind == 2 ? "Update absence" : "Save absence");
    gtk_button_set_label(GTK_BUTTON(state->teacher_edit_button),
                         kind ? "Cancel edit" : "Edit selected");
    gtk_widget_set_sensitive(state->teacher_note_save_button, kind != 2);
    gtk_widget_set_sensitive(state->teacher_absence_save_button, kind != 1);
}

static void refresh_student_table(AppState *state, int view) {
    char buffer[8192];
    if (view == 1) filiere_format_edt(state->session.filiere_id, buffer, sizeof(buffer));
    else if (view == 2) etudiant_format_recommendations(state->session.id, buffer, sizeof(buffer));
    else etudiant_format_summary(state->session.id, buffer, sizeof(buffer));
    table_view_load(&state->student_table, buffer);
}

static void on_logout_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    memset(&state->session, 0, sizeof(state->session));
    show_login_screen(state);
}

static void on_login_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    const char *id = get_widget_text(state->login_id);
    const char *password = get_widget_text(state->login_password);
    if (!db_authenticate_auto(id, password, &state->session)) {
        show_message(state, "Sign in failed", "Invalid ID or password.");
        return;
    }
    if (state->session.role == ROLE_ADMIN) show_admin_screen(state);
    else if (state->session.role == ROLE_ENSEIGNANT) show_teacher_screen(state);
    else if (state->session.role == ROLE_ETUDIANT) show_student_screen(state);
}

static void show_login_screen(AppState *state) {
    state->status = NULL;
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(page, "login-page");
    gtk_widget_set_halign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(page, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(page, 380, -1);

    GtkWidget *title = gtk_label_new("Ecole Supérieur de Technologie");
    gtk_widget_add_css_class(title, "page-title");
    gtk_box_append(GTK_BOX(page), title);
    GtkWidget *subtitle = gtk_label_new("El Kelaa des Sraghna");
    gtk_label_set_wrap(GTK_LABEL(subtitle), TRUE);
    gtk_box_append(GTK_BOX(page), subtitle);
    GtkWidget *subtitle2 = gtk_label_new("Sign in with your ID and Password");
    gtk_label_set_wrap(GTK_LABEL(subtitle2), TRUE);
    gtk_box_append(GTK_BOX(page), subtitle2);

    gtk_box_append(GTK_BOX(page), make_label("User ID"));
    state->login_id = make_entry("e.g. A01, E01, S01", FALSE);
    gtk_box_append(GTK_BOX(page), state->login_id);
    gtk_box_append(GTK_BOX(page), make_label("Password"));
    state->login_password = make_entry("Enter your password", TRUE);
    gtk_box_append(GTK_BOX(page), state->login_password);
    GtkWidget *login = make_button("Sign in", "primary-button");
    g_signal_connect(login, "clicked", G_CALLBACK(on_login_clicked), state);
    gtk_box_append(GTK_BOX(page), login);

    gtk_window_set_child(GTK_WINDOW(state->window), page);
    gtk_widget_grab_focus(state->login_id);
}

static void set_admin_editing(AppState *state, gboolean editing) {
    state->editing = editing;
    const int kinds[] = {ENTITY_STUDENT, ENTITY_TEACHER, ENTITY_FILIERE, ENTITY_MODULE};
    for (int i = 0; i < 4; i++) {
        gboolean active_form = editing && state->admin_table_kind == kinds[i];
        gtk_button_set_label(GTK_BUTTON(state->admin_form_buttons[i]), active_form ? "Save changes" : "Add");
        gtk_widget_set_sensitive(state->admin_form_buttons[i], !editing || active_form);
        gtk_widget_set_sensitive(state->admin_view_buttons[i], !editing);
        if (state->admin_fields[i][0]) {
            gtk_editable_set_editable(GTK_EDITABLE(state->admin_fields[i][0]), !active_form);
        }
    }
    gtk_widget_set_sensitive(state->admin_edit_button, TRUE);
    gtk_button_set_label(GTK_BUTTON(state->admin_edit_button), editing ? "Cancel edit" : "Edit selected");
    gtk_widget_set_sensitive(state->admin_delete_button, !editing);
    for (int i = 0; i < 2; i++) {
        if (state->admin_password_fields[i]) {
            gtk_widget_set_sensitive(state->admin_password_fields[i], !editing ||
                                     (i == 0 && state->admin_table_kind == ENTITY_STUDENT) ||
                                     (i == 1 && state->admin_table_kind == ENTITY_TEACHER));
        }
    }
    for (int i = 0; i < 7; i++) {
        gtk_widget_set_sensitive(state->schedule_fields[i], !editing);
    }
}

static void clear_admin_fields(AppState *state, int kind) {
    int index = kind - ENTITY_STUDENT;
    for (int i = 0; i < 5; i++) {
        if (state->admin_fields[index][i]) set_widget_text(state->admin_fields[index][i], "");
    }
}

static void finish_admin_edit(AppState *state) {
    int kind = state->admin_table_kind;
    set_admin_editing(state, FALSE);
    clear_admin_fields(state, kind);
    refresh_admin_table(state);
}

static void on_admin_form_clicked(GtkButton *button, gpointer user_data) {
    AppState *state = user_data;
    int kind = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "entity-kind"));
    int index = kind - ENTITY_STUDENT;
    GtkWidget **field = state->admin_fields[index];
    const char *id = get_widget_text(field[0]);
    if (!*id) {
        set_status(state, "Enter an ID before saving.");
        return;
    }

    gboolean success = TRUE;
    if (state->editing) {
        if (kind == ENTITY_STUDENT) {
            success = admin_modify_etudiant(id, get_widget_text(field[3]), get_widget_text(field[4]),
                                            get_widget_text(field[2]), get_widget_text(field[1]));
        } else if (kind == ENTITY_TEACHER) {
            success = admin_modify_enseignant(id, get_widget_text(field[3]), get_widget_text(field[4]),
                                              get_widget_text(field[1]), get_widget_text(field[2]));
        } else if (kind == ENTITY_FILIERE) {
            success = admin_modify_filiere(id, get_widget_text(field[2]), get_widget_text(field[1]));
        } else if (kind == ENTITY_MODULE) {
            success = admin_modify_module(id, get_widget_text(field[3]), get_widget_text(field[1]),
                                          get_widget_text(field[2]));
        }
        if (!success) {
            set_status(state, "The selected record could not be updated.");
            return;
        }
        set_status(state, "Changes saved.");
        finish_admin_edit(state);
        return;
    }

    if (kind == ENTITY_STUDENT) {
        admin_add_etudiant(id, get_widget_text(field[3]), get_widget_text(field[4]),
                           get_widget_text(field[2]), get_widget_text(field[1]));
    } else if (kind == ENTITY_TEACHER) {
        admin_add_enseignant(id, get_widget_text(field[3]), get_widget_text(field[4]),
                             get_widget_text(field[1]), get_widget_text(field[2]));
    } else if (kind == ENTITY_FILIERE) {
        Filiere filiere = {0};
        snprintf(filiere.id, sizeof(filiere.id), "%s", id);
        snprintf(filiere.chef_filiere, sizeof(filiere.chef_filiere), "%s", get_widget_text(field[1]));
        snprintf(filiere.nom, sizeof(filiere.nom), "%s", get_widget_text(field[2]));
        filiere_add(&filiere);
    } else if (kind == ENTITY_MODULE) {
        Module module = {0};
        snprintf(module.id, sizeof(module.id), "%s", id);
        snprintf(module.filiere_id, sizeof(module.filiere_id), "%s", get_widget_text(field[1]));
        snprintf(module.enseignant_id, sizeof(module.enseignant_id), "%s", get_widget_text(field[2]));
        snprintf(module.nom_module, sizeof(module.nom_module), "%s", get_widget_text(field[3]));
        module_add(&module);
    }
    set_status(state, "Record added.");
    for (int i = 0; i < 5; i++) if (field[i]) set_widget_text(field[i], "");
    refresh_admin_table(state);
}

static void on_admin_view_clicked(GtkButton *button, gpointer user_data) {
    AppState *state = user_data;
    state->admin_table_kind = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "entity-kind"));
    refresh_admin_table(state);
    set_status(state, "");
}

static void on_admin_edit_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    if (state->editing) {
        finish_admin_edit(state);
        set_status(state, "Edit cancelled.");
        return;
    }

    int row = selected_table_row(&state->admin_table);
    if (row < 0 || row >= state->admin_table.data.row_count) {
        set_status(state, "Select a table row first.");
        return;
    }

    int index = state->admin_table_kind - ENTITY_STUDENT;
    GtkWidget **fields = state->admin_fields[index];
    char (*cells)[96] = state->admin_table.data.cells[row];
    if (state->admin_table_kind == ENTITY_STUDENT) {
        set_widget_text(fields[0], cells[0]);
        set_widget_text(fields[3], cells[1]);
        set_widget_text(fields[4], cells[2]);
        set_widget_text(fields[1], cells[3]);
        set_widget_text(fields[2], "");
    } else if (state->admin_table_kind == ENTITY_TEACHER) {
        set_widget_text(fields[0], cells[0]);
        set_widget_text(fields[3], cells[1]);
        set_widget_text(fields[4], cells[2]);
        set_widget_text(fields[1], cells[3]);
        set_widget_text(fields[2], "");
    } else if (state->admin_table_kind == ENTITY_FILIERE) {
        set_widget_text(fields[0], cells[0]);
        set_widget_text(fields[2], cells[1]);
        set_widget_text(fields[1], cells[2]);
    } else if (state->admin_table_kind == ENTITY_MODULE) {
        set_widget_text(fields[0], cells[0]);
        set_widget_text(fields[3], cells[1]);
        set_widget_text(fields[1], cells[2]);
        set_widget_text(fields[2], cells[3]);
    }
    gtk_notebook_set_current_page(GTK_NOTEBOOK(state->admin_notebook), index);
    set_admin_editing(state, TRUE);
    set_status(state, "Update the fields, then save changes.");
}

static void on_delete_confirm_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    DeleteRequest *request = user_data;
    AppState *state = request->state;
    if (admin_delete_record(request->type, request->id)) {
        set_status(state, "Record deleted.");
        refresh_admin_table(state);
    } else {
        set_status(state, "The selected record could not be deleted.");
    }
    gtk_window_destroy(GTK_WINDOW(request->dialog));
    g_free(request);
}

static void on_delete_cancel_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    DeleteRequest *request = user_data;
    gtk_window_destroy(GTK_WINDOW(request->dialog));
    g_free(request);
}

static gboolean on_delete_dialog_close_request(GtkWindow *window, gpointer user_data) {
    (void)window;
    g_free(user_data);
    return FALSE;
}

static void on_admin_delete_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    int row = selected_table_row(&state->admin_table);
    if (row < 0 || row >= state->admin_table.data.row_count) {
        set_status(state, "Select a table row first.");
        return;
    }

    DeleteRequest *request = g_new0(DeleteRequest, 1);
    request->state = state;
    const char *type = state->admin_table_kind == ENTITY_STUDENT ? "ETUDIANT" :
                       state->admin_table_kind == ENTITY_TEACHER ? "ENSEIGNANT" :
                       state->admin_table_kind == ENTITY_MODULE ? "MODULE" : "FILIERE";
    snprintf(request->type, sizeof(request->type), "%s", type);
    snprintf(request->id, sizeof(request->id), "%s", state->admin_table.data.cells[row][0]);

    GtkWidget *dialog = gtk_window_new();
    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    char message[192];
    snprintf(message, sizeof(message), "Delete %s '%s'?", type, request->id);
    GtkWidget *label = gtk_label_new(message);
    GtkWidget *cancel = make_button("Cancel", "secondary-button");
    GtkWidget *confirm = make_button("Delete", "danger-button");
    request->dialog = dialog;
    gtk_window_set_title(GTK_WINDOW(dialog), "Confirm delete");
    gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(state->window));
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 360, 140);
    gtk_widget_set_margin_start(content, 20);
    gtk_widget_set_margin_end(content, 20);
    gtk_widget_set_margin_top(content, 20);
    gtk_widget_set_margin_bottom(content, 20);
    gtk_label_set_wrap(GTK_LABEL(label), TRUE);
    gtk_box_append(GTK_BOX(content), label);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), confirm);
    gtk_box_append(GTK_BOX(content), buttons);
    gtk_window_set_child(GTK_WINDOW(dialog), content);
    g_signal_connect(cancel, "clicked", G_CALLBACK(on_delete_cancel_clicked), request);
    g_signal_connect(confirm, "clicked", G_CALLBACK(on_delete_confirm_clicked), request);
    g_signal_connect(dialog, "close-request", G_CALLBACK(on_delete_dialog_close_request), request);
    gtk_window_present(GTK_WINDOW(dialog));
}

static void append_admin_form(AppState *state, GtkWidget *notebook, int kind,
                              const char *title, const char **labels, const char **placeholders,
                              int field_count) {
    int index = kind - ENTITY_STUDENT;
    GtkWidget *body = NULL;
    GtkWidget *card = make_card(title, &body);
    GtkWidget *grid = add_form_grid(body);
    for (int i = 0; i < field_count; i++) {
        int col = i % 2;
        int row = i / 2;
        gboolean password = (kind == ENTITY_STUDENT && i == 2) ||
                            (kind == ENTITY_TEACHER && i == 2);
        state->admin_fields[index][i] = add_labeled_entry(grid, col, row,
                                                           labels[i], placeholders[i], password);
    }

    GtkWidget *submit = make_button("Add", "primary-button");
    state->admin_form_buttons[index] = submit;
    g_object_set_data(G_OBJECT(submit), "entity-kind", GINT_TO_POINTER(kind));
    g_signal_connect(submit, "clicked", G_CALLBACK(on_admin_form_clicked), state);
    gtk_box_append(GTK_BOX(body), submit);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), card, gtk_label_new(title));
}

static void on_schedule_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    const char *fid = get_widget_text(state->schedule_fields[0]);
    const char *mid = get_widget_text(state->schedule_fields[1]);
    const char *eid = get_widget_text(state->schedule_fields[2]);
    const char *date = gtk_button_get_label(GTK_BUTTON(state->schedule_fields[3]));
    const char *start = get_widget_text(state->schedule_fields[4]);
    const char *end = get_widget_text(state->schedule_fields[5]);
    const char *room = get_widget_text(state->schedule_fields[6]);
    char slot[64];
    snprintf(slot, sizeof(slot), "%s-%s", start, end);
    admin_add_edt(fid, mid, eid, date, slot, room);
    set_status(state, "Schedule added.");
}

static void on_schedule_date_selected(GtkCalendar *calendar, gpointer user_data) {
    AppState *state = user_data;
    GDateTime *date = gtk_calendar_get_date(calendar);
    char *formatted_date = g_date_time_format(date, "%Y-%m-%d");
    gtk_button_set_label(GTK_BUTTON(state->schedule_fields[3]), formatted_date);
    g_free(formatted_date);
    g_date_time_unref(date);
    gtk_popover_popdown(GTK_POPOVER(state->schedule_date_popover));
}

static void on_schedule_date_button_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    gtk_popover_popup(GTK_POPOVER(state->schedule_date_popover));
}

static void show_admin_screen(AppState *state) {
    char title[256];
    snprintf(title, sizeof(title), "Administration | %.50s %.50s (%.50s)",
             state->session.prenom, state->session.nom, state->session.id);

    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_start(page, 22);
    gtk_widget_set_margin_end(page, 22);
    gtk_widget_set_margin_top(page, 20);
    gtk_widget_set_margin_bottom(page, 18);
    gtk_box_append(GTK_BOX(page), page_header(state, title));

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    gtk_widget_set_vexpand(content, TRUE);
    gtk_box_append(GTK_BOX(page), content);

    state->admin_notebook = gtk_notebook_new();
    gtk_widget_set_size_request(state->admin_notebook, 430, -1);
    gtk_widget_add_css_class(state->admin_notebook, "form-notebook");
    gtk_box_append(GTK_BOX(content), state->admin_notebook);

    const char *student_labels[] = {"ID", "Filiere", "Password", "Nom", "Prenom"};
    const char *student_placeholders[] = {"S02", "RCIA", "Password", "Nom", "Prenom"};
    append_admin_form(state, state->admin_notebook, ENTITY_STUDENT,
                      "Etudiant", student_labels, student_placeholders, 5);
    state->admin_password_fields[0] = state->admin_fields[0][2];

    const char *teacher_labels[] = {"ID", "Specialite", "Password", "Nom", "Prenom"};
    const char *teacher_placeholders[] = {"E03", "Specialite", "Password", "Nom", "Prenom"};
    append_admin_form(state, state->admin_notebook, ENTITY_TEACHER,
                      "Enseignant", teacher_labels, teacher_placeholders, 5);
    state->admin_password_fields[1] = state->admin_fields[1][2];

    const char *filiere_labels[] = {"ID", "Chef Filiere", "Nom Filiere"};
    const char *filiere_placeholders[] = {"ID", "Chef", "Nom"};
    append_admin_form(state, state->admin_notebook, ENTITY_FILIERE,
                      "Filiere", filiere_labels, filiere_placeholders, 3);

    const char *module_labels[] = {"ID", "Filiere ID", "Enseignant ID", "Nom Module"};
    const char *module_placeholders[] = {"M5", "RCIA", "E01", "Nom Module"};
    append_admin_form(state, state->admin_notebook, ENTITY_MODULE,
                      "Module", module_labels, module_placeholders, 4);

    GtkWidget *schedule_body = NULL;
    GtkWidget *schedule_card = make_card("Add EDT schedule", &schedule_body);
    GtkWidget *schedule_grid = add_form_grid(schedule_body);
    state->schedule_fields[0] = add_labeled_entry(schedule_grid, 0, 0, "Filiere", "RCIA", FALSE);
    state->schedule_fields[1] = add_labeled_entry(schedule_grid, 1, 0, "Module", "M2", FALSE);
    state->schedule_fields[2] = add_labeled_entry(schedule_grid, 0, 1, "Enseignant", "E01", FALSE);
    GtkWidget *date_field = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_append(GTK_BOX(date_field), make_label("Date"));
    state->schedule_fields[3] = make_button("", "secondary-button");
    gtk_widget_set_hexpand(state->schedule_fields[3], TRUE);
    gtk_box_append(GTK_BOX(date_field), state->schedule_fields[3]);
    gtk_grid_attach(GTK_GRID(schedule_grid), date_field, 1, 1, 1, 1);

    state->schedule_date_popover = gtk_popover_new();
    state->schedule_calendar = gtk_calendar_new();
    GDateTime *today = g_date_time_new_now_local();
#if GTK_CHECK_VERSION(4, 20, 0)
    gtk_calendar_set_date(GTK_CALENDAR(state->schedule_calendar), today);
#else
    gtk_calendar_select_day(GTK_CALENDAR(state->schedule_calendar), today);
#endif
    char *today_text = g_date_time_format(today, "%Y-%m-%d");
    gtk_button_set_label(GTK_BUTTON(state->schedule_fields[3]), today_text);
    g_free(today_text);
    g_date_time_unref(today);
    gtk_popover_set_child(GTK_POPOVER(state->schedule_date_popover), state->schedule_calendar);
    gtk_widget_set_parent(state->schedule_date_popover, state->schedule_fields[3]);
    g_signal_connect(state->schedule_fields[3], "clicked",
                     G_CALLBACK(on_schedule_date_button_clicked), state);
    g_signal_connect(state->schedule_calendar, "day-selected",
                     G_CALLBACK(on_schedule_date_selected), state);
    state->schedule_fields[4] = add_labeled_entry(schedule_grid, 0, 2, "Start", "08:30", FALSE);
    state->schedule_fields[5] = add_labeled_entry(schedule_grid, 1, 2, "End", "10:30", FALSE);
    state->schedule_fields[6] = add_labeled_entry(schedule_grid, 0, 3, "Room", "Salle A1", FALSE);
    GtkWidget *schedule_save = make_button("Save schedule", "primary-button");
    g_signal_connect(schedule_save, "clicked", G_CALLBACK(on_schedule_clicked), state);
    gtk_box_append(GTK_BOX(schedule_body), schedule_save);
    gtk_notebook_append_page(GTK_NOTEBOOK(state->admin_notebook), schedule_card, gtk_label_new("EDT"));

    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_hexpand(right, TRUE);
    gtk_widget_set_vexpand(right, TRUE);
    gtk_box_append(GTK_BOX(content), right);

    GtkWidget *view_buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(right), view_buttons);
    const char *view_names[] = {"Filieres", "Modules", "Etudiants", "Enseignants"};
    const int view_kinds[] = {ENTITY_FILIERE, ENTITY_MODULE, ENTITY_STUDENT, ENTITY_TEACHER};
    for (int i = 0; i < 4; i++) {
        GtkWidget *button = make_button(view_names[i], "secondary-button");
        state->admin_view_buttons[i] = button;
        g_object_set_data(G_OBJECT(button), "entity-kind", GINT_TO_POINTER(view_kinds[i]));
        g_signal_connect(button, "clicked", G_CALLBACK(on_admin_view_clicked), state);
        gtk_box_append(GTK_BOX(view_buttons), button);
    }

    state->admin_table = make_table_view();
    gtk_box_append(GTK_BOX(right), state->admin_table.root);
    gtk_widget_set_vexpand(state->admin_table.root, TRUE);
    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    state->admin_edit_button = make_button("Edit selected", "primary-button");
    state->admin_delete_button = make_button("Delete selected", "danger-button");
    g_signal_connect(state->admin_edit_button, "clicked", G_CALLBACK(on_admin_edit_clicked), state);
    g_signal_connect(state->admin_delete_button, "clicked", G_CALLBACK(on_admin_delete_clicked), state);
    gtk_box_append(GTK_BOX(actions), state->admin_edit_button);
    gtk_box_append(GTK_BOX(actions), state->admin_delete_button);
    gtk_box_append(GTK_BOX(right), actions);

    state->status = make_status();
    gtk_box_append(GTK_BOX(page), state->status);
    state->admin_table_kind = ENTITY_FILIERE;
    state->editing = FALSE;
    refresh_admin_table(state);
    gtk_window_set_child(GTK_WINDOW(state->window), page);
}

static void on_teacher_note_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    const char *student_id = get_widget_text(state->teacher_note_fields[0]);
    const char *module_id = get_widget_text(state->teacher_note_fields[1]);
    const char *value_text = get_widget_text(state->teacher_note_fields[2]);
    char *end = NULL;
    double value = g_ascii_strtod(value_text, &end);
    if (!*student_id || !*module_id || end == value_text || *end || value < 0.0 || value > 20.0) {
        set_status(state, "Enter a student, module, and a valid note from 0 to 20.");
        return;
    }

    int saved = state->teacher_editing_kind == 1
        ? enseignant_update_note(state->teacher_editing_record_index,
                                 state->teacher_editing_student_id,
                                 state->teacher_editing_module_id, value)
        : enseignant_record_note(student_id, module_id, value);
    if (!saved) {
        set_status(state, "Could not save the note.");
        return;
    }
    set_teacher_editing(state, 0);
    refresh_teacher_table(state);
    set_status(state, "Note saved.");
}

static void on_teacher_absence_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    const char *student_id = get_widget_text(state->teacher_absence_fields[0]);
    const char *module_id = get_widget_text(state->teacher_absence_fields[1]);
    const char *date = get_widget_text(state->teacher_absence_fields[2]);
    const char *time = get_widget_text(state->teacher_absence_fields[3]);
    const char *duration_text = get_widget_text(state->teacher_absence_fields[4]);
    char *duration_end = NULL;
    long duration = strtol(duration_text, &duration_end, 10);
    if (!*student_id || !*module_id || !*date || !*time ||
        duration_end == duration_text || *duration_end || duration < 0 || duration > 1000) {
        set_status(state, "Enter a student, module, date, time, and valid duration.");
        return;
    }
    char datetime[64];
    snprintf(datetime, sizeof(datetime), "%s %s", date, time);
    int justified = gtk_check_button_get_active(GTK_CHECK_BUTTON(state->teacher_absence_justified));
    int saved = state->teacher_editing_kind == 2
        ? enseignant_update_absence(state->teacher_editing_record_index,
                                    state->teacher_editing_student_id,
                                    state->teacher_editing_module_id,
                                    state->teacher_editing_old_date,
                                    datetime, (int)duration, justified)
        : enseignant_record_absence(student_id, module_id, datetime,
                                    (int)duration, justified);
    if (!saved) {
        set_status(state, "Could not save the absence.");
        return;
    }
    set_teacher_editing(state, 0);
    refresh_teacher_table(state);
    set_status(state, "Absence saved.");
}

static void on_teacher_refresh_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    refresh_teacher_table(user_data);
}

static void on_teacher_edit_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    if (state->teacher_editing_kind) {
        set_teacher_editing(state, 0);
        set_status(state, "Edit cancelled.");
        return;
    }

    int page = gtk_notebook_get_current_page(GTK_NOTEBOOK(state->teacher_records_notebook));
    if (page == 0) {
        int row = selected_table_row(&state->teacher_notes_table);
        if (row < 0 || row >= state->teacher_note_count) {
            set_status(state, "Select a note row first.");
            return;
        }
        TeacherNoteRecord *record = &state->teacher_notes[row];
        set_widget_text(state->teacher_note_fields[0], record->etudiant_id);
        set_widget_text(state->teacher_note_fields[1], record->module_id);
        set_widget_text(state->teacher_note_fields[2], record->valeur);
        set_teacher_editing(state, 1);
        state->teacher_editing_record_index = record->record_index;
        snprintf(state->teacher_editing_student_id, sizeof(state->teacher_editing_student_id),
                 "%s", record->etudiant_id);
        snprintf(state->teacher_editing_module_id, sizeof(state->teacher_editing_module_id),
                 "%s", record->module_id);
    } else {
        int row = selected_table_row(&state->teacher_absences_table);
        if (row < 0 || row >= state->teacher_absence_count) {
            set_status(state, "Select an absence row first.");
            return;
        }
        TeacherAbsenceRecord *record = &state->teacher_absences[row];
        char date[64], time[32] = "00:00";
        snprintf(date, sizeof(date), "%s", record->date);
        char *space = strchr(date, ' ');
        if (space) {
            *space++ = '\0';
            snprintf(time, sizeof(time), "%.31s", space);
        }
        set_widget_text(state->teacher_absence_fields[0], record->etudiant_id);
        set_widget_text(state->teacher_absence_fields[1], record->module_id);
        set_widget_text(state->teacher_absence_fields[2], date);
        set_widget_text(state->teacher_absence_fields[3], time);
        set_widget_text(state->teacher_absence_fields[4], record->duree);
        gtk_check_button_set_active(GTK_CHECK_BUTTON(state->teacher_absence_justified),
                                    atoi(record->justifiee) != 0);
        set_teacher_editing(state, 2);
        state->teacher_editing_record_index = record->record_index;
        snprintf(state->teacher_editing_student_id, sizeof(state->teacher_editing_student_id),
                 "%s", record->etudiant_id);
        snprintf(state->teacher_editing_module_id, sizeof(state->teacher_editing_module_id),
                 "%s", record->module_id);
        snprintf(state->teacher_editing_old_date, sizeof(state->teacher_editing_old_date),
                 "%s", record->date);
    }
    set_status(state, "Update the fields above, then save your changes.");
}

static void show_teacher_screen(AppState *state) {
    char title[256];
    snprintf(title, sizeof(title), "Enseignant | %.50s %.50s (%.50s)",
             state->session.prenom, state->session.nom, state->session.id);

    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_start(page, 22);
    gtk_widget_set_margin_end(page, 22);
    gtk_widget_set_margin_top(page, 20);
    gtk_widget_set_margin_bottom(page, 18);
    gtk_box_append(GTK_BOX(page), page_header(state, title));

    GtkWidget *forms = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_append(GTK_BOX(page), forms);
    GtkWidget *note_body = NULL;
    GtkWidget *note_card = make_card("Record student note", &note_body);
    GtkWidget *note_grid = add_form_grid(note_body);
    state->teacher_note_fields[0] = add_labeled_entry(note_grid, 0, 0, "Etudiant ID", "S01", FALSE);
    state->teacher_note_fields[1] = add_labeled_entry(note_grid, 1, 0, "Module ID", "M2", FALSE);
    state->teacher_note_fields[2] = add_labeled_entry(note_grid, 0, 1, "Note (/20)", "15.50", FALSE);
    state->teacher_note_save_button = make_button("Save note", "primary-button");
    g_signal_connect(state->teacher_note_save_button, "clicked",
                     G_CALLBACK(on_teacher_note_clicked), state);
    gtk_box_append(GTK_BOX(note_body), state->teacher_note_save_button);
    gtk_box_append(GTK_BOX(forms), note_card);

    GtkWidget *absence_body = NULL;
    GtkWidget *absence_card = make_card("Record student absence", &absence_body);
    GtkWidget *absence_grid = add_form_grid(absence_body);
    state->teacher_absence_fields[0] = add_labeled_entry(absence_grid, 0, 0, "Etudiant ID", "S01", FALSE);
    state->teacher_absence_fields[1] = add_labeled_entry(absence_grid, 1, 0, "Module ID", "M2", FALSE);
    state->teacher_absence_fields[2] = add_labeled_entry(absence_grid, 0, 1, "Date", "2026-12-08", FALSE);
    state->teacher_absence_fields[3] = add_labeled_entry(absence_grid, 1, 1, "Time", "08:30", FALSE);
    state->teacher_absence_fields[4] = add_labeled_entry(absence_grid, 0, 2, "Duration (hours)", "2", FALSE);
    state->teacher_absence_justified = gtk_check_button_new_with_label("Absence justified");
    gtk_grid_attach(GTK_GRID(absence_grid), state->teacher_absence_justified, 1, 2, 1, 1);
    state->teacher_absence_save_button = make_button("Save absence", "primary-button");
    g_signal_connect(state->teacher_absence_save_button, "clicked",
                     G_CALLBACK(on_teacher_absence_clicked), state);
    gtk_box_append(GTK_BOX(absence_body), state->teacher_absence_save_button);
    gtk_box_append(GTK_BOX(forms), absence_card);

    GtkWidget *records_heading = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *records_title = make_label("Student records");
    gtk_widget_add_css_class(records_title, "section-title");
    gtk_widget_set_hexpand(records_title, TRUE);
    gtk_box_append(GTK_BOX(records_heading), records_title);
    state->teacher_edit_button = make_button("Edit selected", "primary-button");
    g_signal_connect(state->teacher_edit_button, "clicked",
                     G_CALLBACK(on_teacher_edit_clicked), state);
    gtk_box_append(GTK_BOX(records_heading), state->teacher_edit_button);
    GtkWidget *refresh = make_button("Refresh", "secondary-button");
    g_signal_connect(refresh, "clicked", G_CALLBACK(on_teacher_refresh_clicked), state);
    gtk_box_append(GTK_BOX(records_heading), refresh);
    gtk_box_append(GTK_BOX(page), records_heading);

    state->teacher_records_notebook = gtk_notebook_new();
    gtk_widget_set_vexpand(state->teacher_records_notebook, TRUE);
    state->teacher_notes_table = make_table_view();
    state->teacher_absences_table = make_table_view();
    gtk_notebook_append_page(GTK_NOTEBOOK(state->teacher_records_notebook),
                             state->teacher_notes_table.root, gtk_label_new("Notes"));
    gtk_notebook_append_page(GTK_NOTEBOOK(state->teacher_records_notebook),
                             state->teacher_absences_table.root, gtk_label_new("Presence"));
    gtk_box_append(GTK_BOX(page), state->teacher_records_notebook);
    state->status = make_status();
    gtk_box_append(GTK_BOX(page), state->status);
    set_teacher_editing(state, 0);
    refresh_teacher_table(state);
    gtk_window_set_child(GTK_WINDOW(state->window), page);
}

static void on_student_view_clicked(GtkButton *button, gpointer user_data) {
    AppState *state = user_data;
    int view = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "student-view"));
    refresh_student_table(state, view);
}

static void show_student_screen(AppState *state) {
    char title[256], buffer[8192];
    snprintf(title, sizeof(title), "Etudiant | %.40s %.40s (%.40s - %.40s)",
             state->session.prenom, state->session.nom,
             state->session.id, state->session.filiere_id);

    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_margin_start(page, 22);
    gtk_widget_set_margin_end(page, 22);
    gtk_widget_set_margin_top(page, 20);
    gtk_widget_set_margin_bottom(page, 18);
    gtk_box_append(GTK_BOX(page), page_header(state, title));

    GtkWidget *toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    const char *names[] = {"Notes & absences", "My schedule", "Study recommendations"};
    for (int i = 0; i < 3; i++) {
        GtkWidget *button = make_button(names[i], i == 0 ? "primary-button" : "secondary-button");
        g_object_set_data(G_OBJECT(button), "student-view", GINT_TO_POINTER(i));
        g_signal_connect(button, "clicked", G_CALLBACK(on_student_view_clicked), state);
        gtk_box_append(GTK_BOX(toolbar), button);
    }
    gtk_box_append(GTK_BOX(page), toolbar);

    state->student_table = make_table_view();
    gtk_widget_set_vexpand(state->student_table.root, TRUE);
    gtk_box_append(GTK_BOX(page), state->student_table.root);
    state->status = make_status();
    gtk_box_append(GTK_BOX(page), state->status);
    etudiant_format_summary(state->session.id, buffer, sizeof(buffer));
    table_view_load(&state->student_table, buffer);
    gtk_window_set_child(GTK_WINDOW(state->window), page);
}

static void load_styles(void) {
    static const char css[] =
        "@define-color app-bg #111827;"
        "@define-color surface #1f2937;"
        "@define-color surface-raised #273449;"
        "@define-color surface-hover #334155;"
        "@define-color border #475569;"
        "@define-color text-main #f8fafc;"
        "@define-color text-muted #84bcff;"
        "@define-color accent #1d4ed8;"
        "@define-color accent-hover #1e40af;"
        "@define-color selection #1e3a5f;"
        "@define-color danger #b42332;"
        "@define-color danger-hover #912018;"
        "window { background-color: @app-bg; color: @text-main; }"
        "label { color: @text-main; }"
        ".page-title { font-size: 22px; font-weight: 700; }"
        ".section-title { font-size: 17px; font-weight: 600; }"
        ".form-card { background-color: @surface; border: 1px solid @border; border-radius: 10px; }"
        ".form-entry { background-color: @surface-raised; color: @text-main; border: 1px solid @border; border-radius: 6px; padding: 8px; caret-color: @text-main; }"
        ".form-entry:focus { border-color: #60a5fa; }"
        "entry placeholder { color: @text-muted; }"
        "button { color: @text-main; border: 1px solid transparent; border-radius: 7px; padding: 8px 14px; background-image: none; }"
        ".primary-button { background-color: @accent; }"
        ".primary-button:hover { background-color: @accent-hover; }"
        ".primary-button:active { background-color: #1e3a8a; }"
        ".secondary-button { background-color: @surface-hover; border-color: @border; }"
        ".secondary-button:hover { background-color: #475569; }"
        ".danger-button { background-color: @danger; }"
        ".danger-button:hover { background-color: @danger-hover; }"
        "button:disabled { background-color: @surface; color: @text-muted; border-color: @border; }"
        "button:focus { outline: 2px solid #93c5fd; outline-offset: 2px; }"
        ".status-text { color: @text-muted; }"
        ".data-table { background-color: @surface; border: 1px solid @border; border-radius: 8px; }"
        ".table-header { background-color: @surface-hover; color: @text-main; font-weight: 700; }"
        ".table-header-cell { background-color: @surface-hover; color: @text-main; }"
        ".table-record { background-color: @surface; border-bottom: 1px solid #374151; }"
        ".table-cell { background-color: @surface; color: @text-main; }"
        ".data-rows { background-color: @surface; color: @text-main; }"
        ".data-rows row { background-color: @surface; color: @text-main; }"
        ".data-rows row:nth-child(even) .table-cell { background-color: #242f3e; }"
        ".data-rows row:hover .table-cell { background-color: @surface-hover; }"
        ".data-rows row:selected, .data-rows row:selected .table-cell { background-color: @selection; color: @text-main; }"
        ".login-page { padding: 24px; }"
        "headerbar, headerbar:backdrop { background-color: @surface; background-image: none; color: @text-main; border-bottom: 1px solid @border; box-shadow: none; }"
        "headerbar .title { color: @text-main; font-weight: 600; }"
        "headerbar button { color: @text-main; background-color: transparent; background-image: none; border: 1px solid transparent; }"
        "headerbar button:hover { color: @text-main; background-color: @surface-hover; }"
        "headerbar button:active { color: @text-main; background-color: @selection; }"
        "headerbar button.window-control { min-width: 34px; min-height: 34px; padding: 6px; border-radius: 50%; background-color: transparent; background-image: none; box-shadow: none; }"
        "headerbar button.window-control image { color: @text-main; background-color: transparent; background-image: none; }"
        "headerbar button.window-control.minimize-control:hover, headerbar button.window-control.maximize-control:hover, headerbar button.window-control.minimize-control:active, headerbar button.window-control.maximize-control:active { color: #ffffff; background-color: @accent; background-image: none; box-shadow: none; }"
        "headerbar button.window-control.close-control:hover, headerbar button.window-control.close-control:active { color: #ffffff; background-color: @danger; background-image: none; box-shadow: none; }"
        "headerbar button.window-control:hover image, headerbar button.window-control:active image { color: #ffffff; background-color: transparent; background-image: none; }"
        "notebook, notebook > stack { background-color: @app-bg; color: @text-main; }"
        "notebook > header { background-color: @surface; border-bottom: 1px solid @border; }"
        "notebook > header > tabs > tab { color: @text-muted; background-color: @surface; background-image: none; border: 1px solid @border; padding: 8px 10px; }"
        "notebook > header > tabs > tab:checked { color: @text-main; background-color: @surface-hover; }"
        "dropdown, dropdown button { color: @text-main; background-color: @surface-raised; background-image: none; border: 1px solid @border; border-radius: 6px; }"
        "dropdown button:hover { background-color: @surface-hover; }"
        "popover, popover contents, dropdown popover listview { color: @text-main; background-color: @surface; }"
        "dropdown popover row { color: @text-main; background-color: @surface; }"
        "dropdown popover row:hover, dropdown popover row:selected { color: @text-main; background-color: @selection; }"
        "calendar, calendar view { color: @text-main; background-color: @surface; }"
        "calendar grid { color: @text-main; background-color: @surface; }"
        "calendar header { color: @text-main; background-color: @surface-hover; }"
        "calendar button { color: @text-main; background-color: @surface-raised; background-image: none; }"
        "calendar button:hover { color: @text-main; background-color: @surface-hover; }"
        "calendar button:checked { color: @text-main; background-color: @accent; }"
        "checkbutton { color: @text-main; }"
        "checkbutton check { background-color: @surface-raised; border: 1px solid @border; }"
        "checkbutton:checked check { background-color: @accent; border-color: @accent; }"
        "scrolledwindow, viewport { background-color: @surface; }";
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, css);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
                                               GTK_STYLE_PROVIDER(provider),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

static GtkWidget *make_window_control(const char *icon_name, const char *accessible_name,
                                     const char *css_class, GCallback callback,
                                     AppState *state) {
    GtkWidget *button = gtk_button_new();
    GtkWidget *image = gtk_image_new_from_icon_name(icon_name);
    gtk_button_set_child(GTK_BUTTON(button), image);
    gtk_widget_add_css_class(button, "window-control");
    gtk_widget_add_css_class(button, css_class);
    gtk_widget_set_tooltip_text(button, accessible_name);
    gtk_accessible_update_property(GTK_ACCESSIBLE(button),
                                   GTK_ACCESSIBLE_PROPERTY_LABEL, accessible_name, -1);
    g_signal_connect(button, "clicked", callback, state);
    return button;
}

static void on_minimize_window_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    gtk_window_minimize(GTK_WINDOW(((AppState *)user_data)->window));
}

static void on_maximize_window_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    AppState *state = user_data;
    if (gtk_window_is_maximized(GTK_WINDOW(state->window))) {
        gtk_window_unmaximize(GTK_WINDOW(state->window));
        gtk_image_set_from_icon_name(GTK_IMAGE(gtk_button_get_child(GTK_BUTTON(state->maximize_button))),
                                     "window-maximize-symbolic");
    } else {
        gtk_window_maximize(GTK_WINDOW(state->window));
        gtk_image_set_from_icon_name(GTK_IMAGE(gtk_button_get_child(GTK_BUTTON(state->maximize_button))),
                                     "window-restore-symbolic");
    }
}

static void on_close_window_clicked(GtkButton *button, gpointer user_data) {
    (void)button;
    gtk_window_close(GTK_WINDOW(((AppState *)user_data)->window));
}

static void on_activate(GtkApplication *application, gpointer user_data) {
    AppState *state = user_data;
    state->app = application;
    state->window = gtk_application_window_new(application);
    gtk_window_set_title(GTK_WINDOW(state->window), "School Management System");
    GtkWidget *titlebar = gtk_header_bar_new();
    GtkWidget *title = gtk_label_new("School Management System");
    gtk_widget_add_css_class(title, "title");
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(titlebar), title);
    gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(titlebar), FALSE);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(titlebar),
        make_window_control("window-close-symbolic", "Close", "close-control",
                            G_CALLBACK(on_close_window_clicked), state));
    state->maximize_button = make_window_control(
        "window-maximize-symbolic", "Maximize", "maximize-control",
        G_CALLBACK(on_maximize_window_clicked), state);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(titlebar), state->maximize_button);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(titlebar),
        make_window_control("window-minimize-symbolic", "Minimize", "minimize-control",
                            G_CALLBACK(on_minimize_window_clicked), state));
    gtk_window_set_titlebar(GTK_WINDOW(state->window), titlebar);
    gtk_window_set_default_size(GTK_WINDOW(state->window), 1200, 780);
    gtk_window_set_resizable(GTK_WINDOW(state->window), TRUE);
    load_styles();
    show_login_screen(state);
    gtk_window_present(GTK_WINDOW(state->window));
}

int school_ui_main(int argc, char **argv) {
    AppState state = {0};
    GtkApplication *application = gtk_application_new("org.school.management",
                                                       G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(application, "activate", G_CALLBACK(on_activate), &state);
    int status = g_application_run(G_APPLICATION(application), argc, argv);
    g_object_unref(application);
    return status;
}

static void db_format_users_by_type(const char *type, char *out_buf, size_t buf_size) {
    out_buf[0] = '\0';
    FILE *fp = fopen(DB_PATH, "r");
    if (!fp) {
        snprintf(out_buf, buf_size, "Error: Could not open database.csv");
        return;
    }

    char line[MAX_LINE];
    int line_no = 0;
    size_t offset = 0;
    if (strcmp(type, "ETUDIANT") == 0) {
        offset += snprintf(out_buf + offset, buf_size - offset,
                           "ID     | Nom            | Prenom         | Filiere\r\n"
                           "-------+----------------+----------------+--------\r\n");
    } else {
        offset += snprintf(out_buf + offset, buf_size - offset,
                           "ID     | Nom            | Prenom         | Specialite\r\n"
                           "-------+----------------+----------------+---------------\r\n");
    }

    while (fgets(line, sizeof(line), fp) && offset < buf_size - 1) {
        if (line_no++ == 0) continue;
        char *cols[MAX_COLS];
        split_csv_row(line, cols);
        if (strcmp(cols[0], type) == 0) {
            if (strcmp(type, "ETUDIANT") == 0) {
                offset += snprintf(out_buf + offset, buf_size - offset,
                                   "%-6.6s | %-14.14s | %-14.14s | %-8.8s\r\n",
                                   cols[1], cols[2], cols[3], cols[5]);
            } else {
                offset += snprintf(out_buf + offset, buf_size - offset,
                                   "%-6.6s | %-14.14s | %-14.14s | %-15.15s\r\n",
                                   cols[1], cols[2], cols[3], cols[4]);
            }
        }
    }
    fclose(fp);
}
