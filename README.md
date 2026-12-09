# School Management System

A Windows desktop application written in C. It uses GTK 4 for its graphical
interface and `database.csv` for persistent school data.

## What the application is for

The application has separate screens based on the account used to sign in:

- **Admin** manages teachers, students, programs (filieres), modules, and
  schedules. Supported records can be selected in tables for editing or
  deletion.
- **Teacher** views students belonging to their modules, records and edits
  grades, and manages absences. Notes and presence information are shown
  separately.
- **Student** views their grades and absences, along with study and attendance
  recommendations.
- **Filiere and module views** show program, module, and schedule information.

## How the code is organized

The application starts in `main.c`. It contains the shared CSV parsing and
append helpers, authenticates the entered ID and password against
`database.csv`, and hands control to the GTK application in `gtk_ui.c`.
After authentication, the GTK interface opens the screen appropriate to the
account's role.

The role and school-data operations are kept in separate C files:

- `admin.c` adds, edits, and deletes administrative records.
- `enseignant.c` records, lists, and updates grades and absences, and formats
  teacher views.
- `etudiant.c` formats a student's summary and recommendations.
- `filiere.c` manages programs, student counts, and schedules.
- `module.c` adds and displays modules.

`school.h` is the shared interface: it defines data structures, constants,
and declarations used by the C files. The root `Makefile` compiles all of
these source files together into `school_system.exe`.

The folders `admin/`, `enseignant/`, `etudiant/`, `filiere/`, and `module/`
contain walkthroughs explaining how to implement their corresponding C
modules. Build the complete application from the project root, where the
source files and main Makefile are located.

## How the data is stored

The application reads and writes `database.csv` in its current working
directory. Each row has nine comma-separated columns. Column 0 identifies
the record type, and the remaining columns are used as follows:

| Record type | Columns 1 onward |
|---|---|
| `ADMIN` | ID, name, first name, password |
| `ENSEIGNANT` | ID, name, first name, specialty, password |
| `ETUDIANT` | ID, name, first name, password, filiere ID |
| `FILIERE` | ID, name, filiere manager, student count |
| `MODULE` | ID, module name, filiere ID, teacher ID |
| `NOTE` | student ID, module ID, grade |
| `ABSENCE` | student ID, module ID, date, hours, justified flag |
| `EDT` | filiere ID, module ID, teacher ID, day, time slot, room |

`DB_PATH` in `school.h` is set to the relative path `database.csv`. Start the
application with the project root as the working directory so it uses the
included data file. The CSV parser splits fields at commas and does not
handle quoted commas, so field values should not contain commas.

## Clone the repository

Clone the repository using its Git URL, then open PowerShell in the cloned
project directory (the directory containing `Makefile` and `main.c`):

```powershell
$repoUrl = Read-Host "Repository URL"
git clone $repoUrl school_system
Set-Location .\school_system
```

Enter the repository's Git URL when prompted. The command clones it into a
`school_system` folder and changes to that folder.

## Build and launch on Windows

The Makefile requires GCC, GTK 4.12 or newer, `pkg-config`, and Make. With
MSYS2 installed at `C:\msys64`, install the required packages from the MSYS2
UCRT64 terminal if they are not already installed:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-gtk4 mingw-w64-ucrt-x86_64-pkgconf make
```

In PowerShell, from the project root, add the MSYS2 tools to `PATH`, force a
full rebuild, and launch the application:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;C:\msys64\usr\bin;' + $env:PATH
& 'C:\msys64\usr\bin\make.exe' -B
.\school_system.exe
```

The `-B` option forces Make to rebuild the executable. Run the final command
from the project root so the application loads the intended `database.csv`.
