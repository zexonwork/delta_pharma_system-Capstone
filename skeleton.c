#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>

void gotoxy (int x, int y);
void buffer(void);
void waitEnterkey(void);
void header_title(void);
void customerLog(void);
void adminLog(void);

COORD coord = {0, 0};
int main()
{
    int choice;
    do
    {
        system("cls");
        header_title();
        gotoxy(35, 7);
        printf("1. Customer Login");
        gotoxy(35, 8);
        printf("2. Admin Login");
        gotoxy(35, 9);
        printf("3. Exit");
        gotoxy(35, 12);
        printf("Enter choice: ");

        if (scanf("%d", &choice) != 1) choice = 0;
        buffer();

        switch (choice)
        {
        case 1:
            customerLog();
            break;
        case 2:
            adminLog();
            break;
        case 3:
            break;
        default:
            gotoxy(35, 13);
            printf("Invalid choice!");
            waitEnterkey();
        }
    }
    while (choice != 3);

    system("cls");
    printf("Thank you for using the system\n");


    return 0;
}
void gotoxy (int x, int y)//cursor console position
{
    coord.X = x;
    coord.Y = y;
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
}

void buffer(void)//Takes the input only for the not the characters or letters
{
    int charac;
    while((charac = getchar())!= '\n' && charac != EOF);//Special constant EOF in stdin val=-1

}

void waitEnterkey(void)//wait for the enter to show the message correctly
{
    printf("Please Press ENTER to continue....");
    getchar();
}

void header_title(void)
{
    char date[20];
    time_t now = time(NULL);
    strftime(date, sizeof date, "%d %B %Y", localtime(&now));//string format time-strftime

    gotoxy(30, 1);
    printf("===  DELTA PHARMA  ===");
    gotoxy(28, 2);
    printf("37 A/B,Mirpur-2,Dhaka-1216");
    gotoxy(32, 3);
    printf("Date: %s", date);
}
void customerLog(void)
{
    system("cls");
    gotoxy(30, 6);
    printf("This is customer login;)");
    gotoxy(30, 8);
    waitEnterkey();
}

void adminLog(void)
{
    system("cls");
    gotoxy(30, 6);
    printf("This is admin login ;)");
    gotoxy(30, 8);
    waitEnterkey();
}
