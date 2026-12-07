/* Delta Pharma - Windows console project. Build with a C11 compiler. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>

/* Change these four strings to try different test accounts. */
static const char MGMT_USER[] = "management";
static const char MGMT_PASS[] = "adminnewpass";
static const char PHARM_USER[] = "pharmacist";
static const char PHARM_PASS[] = "pharma123";

#define MEDICINE_FILE "medicines.dat"
#define TEMP_FILE     "medicines.tmp"
#define LOCK_FILE     "medicines.lock"
#define MAX_NUMBER    999999

/* Keep these fields in order so existing medicines.dat files still open. */
typedef struct {
    int id;
    char name[40];
    char category[30];
    int quantity;
    double price;
    char expiry[11];
} Medicine;

enum Search { SHOW_ALL, BY_ID, BY_NAME, BY_CATEGORY };
enum Change { ADD_MEDICINE, UPDATE_MEDICINE, DELETE_MEDICINE };

/* ----- Console and input ----- */

static void gotoxy(short x, short y)
{
    COORD position = {x, y};
    fflush(stdout);
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), position);
}

static void screen(const char *heading, int login)
{
    time_t now = time(NULL);
    struct tm *today = localtime(&now);
    char date[40];

    /* B0 = light cyan with black text. 0F = black with white text. */
    system(login ? "color 0F & cls" : "color B0 & cls");
    puts("                    === DELTA PHARMA ===");
    puts("                 37 A/B, Mirpur-2, Dhaka-1216");
    if (today && strftime(date, sizeof date, "%d %B %Y", today))
        printf("                    Date: %s\n", date);
    else
        puts("                    Date unavailable");
    printf("\n%s\n\n", heading);
}

static void waitEnterkey(void)
{
    int ch;
    printf("Press ENTER to continue...");
    fflush(stdout);
    do {
        ch = getchar();
    } while (ch != '\n' && ch != EOF);
}

/* 1 = valid line, 0 = end of input, -1 = invalid line (already consumed). */
static int readLine(char *text, size_t size)
{
    size_t length = 0;
    int invalid = 0, ch;

    fflush(stdout);
    while ((ch = getchar()) != '\n' && ch != EOF) {
        if (ch == '\0' || length == size - 1)
            invalid = 1;
        else
            text[length++] = (char)ch;
    }
    text[length] = '\0';
    if (ch == EOF && (ferror(stdin) || length == 0))
        return 0;
    if (invalid || strspn(text, " \t\v\f\r") == length)
        return -1;
    return 1;
}

static int readText(const char *prompt, char *text, size_t size)
{
    for (;;) {
        printf("%s", prompt);
        int status = readLine(text, size);
        if (status >= 0)
            return status;
        printf("Enter a value of up to %zu characters.\n", size - 1);
    }
}

/* The number parsers leave a pointer to the first character after the number. */
static int onlyWhitespace(const char *text)
{
    while (isspace((unsigned char)*text))
        text++;
    return *text == '\0';
}

static int readInteger(const char *prompt, int minimum, int maximum, int *value)
{
    char text[80], *end;
    while (readText(prompt, text, sizeof text)) {
        errno = 0;
        long n = strtol(text, &end, 10);
        if (end != text && onlyWhitespace(end) &&
            errno != ERANGE && n >= minimum && n <= maximum) {
            *value = (int)n;
            return 1;
        }
        printf("Enter a whole number from %d to %d.\n", minimum, maximum);
    }
    return 0;
}

static int readPrice(double *price)
{
    char text[80], *end;
    while (readText("Unit price (BDT): ", text, sizeof text)) {
        errno = 0;
        double n = strtod(text, &end);
        if (end != text && onlyWhitespace(end) &&
            errno != ERANGE && n >= 0 && n <= 999999.99) {
            *price = n;
            return 1;
        }
        puts("Enter a price from 0 to 999999.99.");
    }
    return 0;
}

/* Each menu has numbered items, followed by a separate zero/back option. */
static int menu(const char *heading, const char *items[], int count, const char *back)
{
    int choice = 0;
    screen(heading, 0);
    for (int i = 0; i < count; i++)
        printf("[%d] %s\n", i + 1, items[i]);
    printf("[0] %s\n\n", back);
    readInteger("Enter choice: ", 0, count, &choice);
    return choice;  /* End of input also returns to the calling menu. */
}

static void placeholder(const char *feature)
{
    printf("\n%s\nThis feature is a placeholder.\n", feature);
    waitEnterkey();
}

static int getPassword(char *password, size_t size)
{
    size_t length = 0;
    fflush(stdout);
    for (;;) {
        int key = _getch();
        if (key == 27 || key == EOF)
            return 0;
        if (key == '\r') {
            if (length >= size)
                password[0] = '\0';  /* A long password cannot match a shorter one. */
            else
                password[length] = '\0';
            return 1;
        }
        if (key == 0 || key == 224) {
            _getch();       /* Windows sends a second code for special keys. */
        } else if (key == '\b' && length > 0) {
            length--;
            if (length < size - 1)
                printf("\b \b");
        } else if (key >= 32 && key <= 126) {
            if (length < size - 1) {
                password[length] = (char)key;
                putchar('*');
            }
            length++;
        }
        fflush(stdout);
    }
}

/* ----- Medicine records ----- */

static int validExpiry(const char *date)
{
    int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int year, month, day;
    if (strlen(date) != 10 || date[4] != '-' || date[7] != '-')
        return 0;
    for (int i = 0; i < 10; i++)
        if (i != 4 && i != 7 && !isdigit((unsigned char)date[i]))
            return 0;
    if (sscanf(date, "%d-%d-%d", &year, &month, &day) != 3 ||
        year < 2000 || month < 1 || month > 12)
        return 0;
    if (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0))
        days[1] = 29;
    return day >= 1 && day <= days[month - 1];
}

/* 1 = complete record, 0 = clean end of file, -1 = damaged file or read error. */
static int readMedicine(FILE *file, Medicine *m)
{
    size_t bytes = fread(m, 1, sizeof *m, file);
    if (ferror(file)) {
        perror("Cannot read medicine file");
        return -1;
    }
    if (bytes == 0)
        return 0;
    /* Check string boundaries before passing file data to any string function. */
    if (bytes != sizeof *m ||
        !memchr(m->name, '\0', sizeof m->name) ||
        !memchr(m->category, '\0', sizeof m->category) ||
        !memchr(m->expiry, '\0', sizeof m->expiry) ||
        m->id < 1 || m->id > MAX_NUMBER || m->quantity < 0 ||
        m->quantity > MAX_NUMBER || !(m->price >= 0 && m->price <= 999999.99) ||
        !validExpiry(m->expiry)) {
        puts("Invalid medicine record. Check medicines.dat.");
        return -1;
    }
    return 1;
}

static int containsText(const char *text, const char *query)
{
    for (; *text; text++) {
        size_t i = 0;
        while (query[i] && text[i] &&
               tolower((unsigned char)text[i]) == tolower((unsigned char)query[i]))
            i++;
        if (query[i] == '\0')
            return 1;
    }
    return 0;
}

static void medicineDetails(const Medicine *m)
{
    printf("\nID: %d\nName: %s\nCategory: %s\n", m->id, m->name, m->category);
    printf("Stock: %d\nPrice: BDT %.2f\nExpiry: %s\n\n",
           m->quantity, m->price, m->expiry);
}

/* Browse and search use the same table and read only one record at a time. */
static void listMedicines(enum Search mode, int id, const char *query)
{
    FILE *file = fopen(MEDICINE_FILE, "rb");
    Medicine m;
    int count = 0, status;
    if (file == NULL) {
        if (errno == ENOENT)
            puts("No medicines have been added yet.");
        else
            perror("Cannot open medicine file");
        return;
    }
    printf("%-6s %-18s %-12s %6s %10s %10s\n",
           "ID", "Name", "Category", "Stock", "Price(BDT)", "Expiry");
    while ((status = readMedicine(file, &m)) == 1) {
        if ((mode == BY_ID && m.id != id) ||
            (mode == BY_NAME && !containsText(m.name, query)) ||
            (mode == BY_CATEGORY && !containsText(m.category, query)))
            continue;
        printf("%-6d %-18.18s %-12.12s %6d %10.2f %10s\n",
               m.id, m.name, m.category, m.quantity, m.price, m.expiry);
        count++;
        if (mode == BY_ID)
            break;          /* IDs are unique. Text searches may have more matches. */
    }
    fclose(file);
    if (status < 0)
        return;
    if (mode == SHOW_ALL)
        printf("Total medicine records: %d\n", count);
    else if (count == 0)
        puts("No matching medicine found.");
    else
        printf("Matching records: %d\n", count);
}

static void browseMedicines(void)
{
    screen("BROWSE ALL MEDICINES", 0);
    listMedicines(SHOW_ALL, 0, "");
    waitEnterkey();
}

static void searchMedicines(void)
{
    const char *items[] = {"Search by ID", "Search by Name", "Search by Category"};
    for (;;) {
        int choice = menu("SEARCH MEDICINE", items, 3, "Back");
        int id = 0;
        char query[40] = "";
        if (choice == 0)
            return;
        if (choice == BY_ID) {
            if (!readInteger("Medicine ID: ", 1, MAX_NUMBER, &id))
                return;
        } else if (!readText("Search text: ", query, sizeof query))
            return;
        listMedicines((enum Search)choice, id, query);
        waitEnterkey();
    }
}

static int readChanges(enum Change action, Medicine *m)
{
    char answer[8];
    if (action == ADD_MEDICINE) {
        if (!readText("Medicine name: ", m->name, sizeof m->name) ||
            !readText("Category: ", m->category, sizeof m->category))
            return 0;
    } else {
        medicineDetails(m);
    }
    if (action == DELETE_MEDICINE) {
        if (readText("Delete this medicine? (y/n): ", answer, sizeof answer) &&
            (strcmp(answer, "y") == 0 || strcmp(answer, "Y") == 0))
            return 1;
        puts("Deletion cancelled.");
        return 0;
    }
    if (!readInteger("Stock quantity: ", 0, MAX_NUMBER, &m->quantity) ||
        !readPrice(&m->price))
        return 0;
    if (action == ADD_MEDICINE) {
        while (readText("Expiry (YYYY-MM-DD): ", m->expiry, sizeof m->expiry)) {
            if (validExpiry(m->expiry))
                return 1;
            puts("Enter a valid date from 2000-01-01 to 9999-12-31.");
        }
        return 0;
    }
    return 1;
}

/* Make one sequential pass. Copy other medicines, edit a matching record,
   or skip it after the user confirms deletion. */
static int stageChange(FILE *source, FILE *temp, enum Change action, int id)
{
    Medicine current;
    int found = 0;
    int status = 0;
    while (source && (status = readMedicine(source, &current)) == 1) {
        if (current.id == id) {
            if (action == ADD_MEDICINE) {
                puts("That medicine ID already exists.");
                return 0;
            }
            if (found) {
                puts("Two records have this ID. Check medicines.dat.");
                return 0;
            }
            found = 1;
            if (!readChanges(action, &current))
                return 0;
            if (action == DELETE_MEDICINE)
                continue;
        }
        if (fwrite(&current, sizeof current, 1, temp) != 1) {
            perror("Cannot write medicine");
            return 0;
        }
    }
    if (status < 0)
        return 0;

    /* Reaching the end proves that a new ID is available. */
    if (action == ADD_MEDICINE) {
        Medicine added = {0};
        added.id = id;
        if (!readChanges(action, &added))
            return 0;
        if (fwrite(&added, sizeof added, 1, temp) != 1) {
            perror("Cannot add medicine");
            return 0;
        }
        return 1;
    }
    if (!found)
        puts("No medicine found with that ID.");
    return found;
}

static void changeMedicine(enum Change action, int id)
{
    FILE *source = fopen(MEDICINE_FILE, "rb");
    if (source == NULL && errno != ENOENT) {
        perror("Cannot open medicine file");
        return;
    }
    FILE *temp = fopen(TEMP_FILE, "wb");
    if (temp == NULL) {
        perror("Cannot create temporary file");
        if (source)
            fclose(source);
        return;
    }
    int ready = stageChange(source, temp, action, id);
    if (source)
        fclose(source);
    if (fclose(temp) != 0) {
        perror("Cannot finish writing the medicine file");
        ready = 0;
    }
    /* Both files must be closed before Windows can replace the inventory. */
    if (ready && MoveFileExA(TEMP_FILE, MEDICINE_FILE, MOVEFILE_REPLACE_EXISTING)) {
        const char *messages[] = {
            "Medicine added successfully.", "Medicine updated successfully.",
            "Medicine deleted successfully."
        };
        puts(messages[action]);
    } else {
        if (ready)
            puts("Could not replace the inventory. The original was kept.");
        remove(TEMP_FILE);
    }
}

static void editInventory(enum Change action, const char *title)
{
    int id;
    screen(title, 0);
    if (!readInteger("Medicine ID: ", 1, MAX_NUMBER, &id))
        return;

    /* The zero share mode gives one staff session at a time write access.
       Windows removes the lock file when the handle closes, even after a crash. */
    HANDLE lock = CreateFileA(LOCK_FILE, GENERIC_WRITE | DELETE, 0, NULL, OPEN_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (lock == INVALID_HANDLE_VALUE)
        puts("Cannot edit inventory. Check folder access or try again after the other edit.");
    else {
        changeMedicine(action, id);
        CloseHandle(lock);
    }
    waitEnterkey();
}

/* ----- Role menus ----- */

static void inventoryMenu(void)
{
    const char *items[] = {"Browse All Medicines", "Search Medicine"};
    for (;;) {
        switch (menu("BROWSE & SEARCH INVENTORY", items, 2, "Back")) {
        case 1: browseMedicines(); break;
        case 2: searchMedicines(); break;
        case 0: return;
        }
    }
}

static void customerLog(void)
{
    const char *items[] = {
        "Browse All Medicines", "Search Medicine (by Name / Category)",
        "Add Medicine to Cart", "View / Edit Cart", "Checkout & Generate Offline Bill Receipt"
    };
    for (;;) {
        int choice = menu("CUSTOMER PORTAL — SELF-SERVICE", items, 5, "Return to Main Menu");
        switch (choice) {
        case 0: return;
        case 1: browseMedicines(); break;
        case 2: searchMedicines(); break;
        default: placeholder(items[choice - 1]); break;
        }
    }
}

static void pharmacistMenu(int fromManagement)
{
    const char *items[] = {
        "Browse & Search Inventory", "Add New Medicine", "Update Medicine Stock / Price",
        "Delete Medicine Record", "Direct Counter Bill"
    };
    const char *back = fromManagement ? "Back to Management Menu" : "Logout (Return to Main Menu)";
    for (;;) {
        int choice = menu("PHARMACIST OPERATIONS PANEL", items, 5, back);
        switch (choice) {
        case 0: return;
        case 1: inventoryMenu(); break;
        case 2: editInventory(ADD_MEDICINE, items[1]); break;
        case 3: editInventory(UPDATE_MEDICINE, items[2]); break;
        case 4: editInventory(DELETE_MEDICINE, items[3]); break;
        case 5: placeholder(items[4]); break;
        }
    }
}

static void managementMenu(void)
{
    const char *items[] = {
        "Manage Pharmacist Accounts (Add / Edit / Remove Pharmacist)",
        "View Monthly Sales Report", "Inventory Overview & Low-Stock / Expiry Alerts",
        "Open Pharmacist Operations Panel"
    };
    for (;;) {
        int choice = menu("MANAGEMENT & EXECUTIVE CONTROL PANEL", items, 4,
                          "Logout (Return to Main Menu)");
        switch (choice) {
        case 0: return;
        case 4: pharmacistMenu(1); break;
        default: placeholder(items[choice - 1]); break;
        }
    }
}

static void adminLog(void)
{
    char username[20], password[20];
    screen("ADMIN & STAFF AUTHENTICATION", 1);
    puts("+--------------------------------------------------------+");
    puts("| Username / Staff ID:                                   |");
    puts("| Password:                                              |");
    puts("+--------------------------------------------------------+");
    puts("Username 0 = return. Password ESC = cancel.");
    /* The input rows stay fixed even when the date is unavailable. */
    gotoxy(23, 7);
    int status = readLine(username, sizeof username);
    if (status < 0) {
        gotoxy(0, 12);
        puts("Enter a username of up to 19 characters.");
        waitEnterkey();
        return;
    }
    if (status == 0 || strcmp(username, "0") == 0)
        return;
    gotoxy(12, 8);
    if (!getPassword(password, sizeof password))
        return;
    if (strcmp(username, MGMT_USER) == 0 && strcmp(password, MGMT_PASS) == 0)
        managementMenu();
    else if (strcmp(username, PHARM_USER) == 0 && strcmp(password, PHARM_PASS) == 0)
        pharmacistMenu(0);
    else {
        gotoxy(0, 12);
        puts("Wrong username or password!");
        waitEnterkey();
    }
}

int main(void)
{
    const char *items[] = {"Customer Self-Service", "Admin / Staff Login"};
    SetConsoleOutputCP(CP_UTF8);
    for (;;) {
        switch (menu("DELTA PHARMA SYSTEM — MAIN MENU", items, 2, "Exit System")) {
        case 1: customerLog(); break;
        case 2: adminLog(); break;
        case 0:
            puts("Thank you for using the system.");
            return 0;
        }
    }
}
