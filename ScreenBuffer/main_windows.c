/*
 * Работа с буфером экрана — Windows-версия (windows.h)
 *
 * Те же три задания, что и в macOS-версии, но на настоящем консольном
 * API Windows из лекции:
 *
 *   Задание 1: WriteConsoleOutputAttribute / ReadConsoleOutputAttribute
 *              — установка и чтение атрибутов текста консоли;
 *   Задание 2: CreateConsoleScreenBuffer + WriteConsoleOutput (Unicode,
 *              поле WCHAR из CHAR_INFO) + SetConsoleActiveScreenBuffer —
 *              вывод содержимого файла в новый буфер экрана;
 *   Задание 3: копирование файлов на стандартное устройство вывода
 *              (CreateFile/ReadFile/WriteFile), параметр -s.
 *
 * Сборка (Visual Studio): File -> New -> Project -> Empty Project (C++),
 * добавить этот файл, собрать. Командной строкой: cl /W4 /utf-8 main_windows.c
 * Файл должен быть сохранен в кодировке UTF-8.
 *
 * Запуск:
 *   ScreenBuffer.exe            — демонстрация всех трех заданий;
 *   ScreenBuffer.exe [-s] файл… — задание 3 (копирование на stdout).
 */

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static COORD makePosition(SHORT x, SHORT y)
{
    COORD c;
    c.X = x;
    c.Y = y;
    return c;
}

static SMALL_RECT makeRegion(SHORT left, SHORT top, SHORT right, SHORT bottom)
{
    SMALL_RECT r;
    r.Left = left;
    r.Top = top;
    r.Right = right;
    r.Bottom = bottom;
    return r;
}

static void clearConsole(HANDLE hOut)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    DWORD written;
    COORD origin = makePosition(0, 0);

    if (!GetConsoleScreenBufferInfo(hOut, &info)) return;
    FillConsoleOutputCharacterA(hOut, ' ',
                                (DWORD)info.dwSize.X * (DWORD)info.dwSize.Y,
                                origin, &written);
    SetConsoleCursorPosition(hOut, origin);
}

/* ------------------------------------------------------------------ */
/* Задание 1: установка и чтение атрибутов текста                     */
/* ------------------------------------------------------------------ */

static void showPalette(HANDLE hOut)
{
    WORD expected[16];
    WORD actual[16] = { 0 };
    DWORD written = 0;
    DWORD loaded = 0;
    int i;
    int match;

    for (i = 0; i < 7; i++) {
        expected[i] = (WORD)(i + 1);
        expected[8 + i] = (WORD)((i + 1) | FOREGROUND_INTENSITY);
    }
    /* цвет 0 (черный) — на белом фоне, чтобы буква была видна */
    expected[7] = BACKGROUND_BLUE | BACKGROUND_GREEN | BACKGROUND_RED;
    expected[15] = (WORD)(expected[7] | FOREGROUND_INTENSITY);

    /* буквы A..P в строке 4 (координаты клеток, начиная с (2, 4)) */
    for (i = 0; i < 16; i++) {
        COORD pos = makePosition((SHORT)(2 + i), 4);
        FillConsoleOutputCharacterA(hOut, (CHAR)('A' + i), 1, pos, &written);
    }

    /* WriteConsoleOutputAttribute: массив атрибутов -> клетки буфера */
    WriteConsoleOutputAttribute(hOut, expected, 16, makePosition(2, 4), &written);

    /* ReadConsoleOutputAttribute: клетки буфера -> массив атрибутов */
    ReadConsoleOutputAttribute(hOut, actual, 16, makePosition(2, 4), &loaded);

    SetConsoleCursorPosition(hOut, makePosition(0, 6));
    printf("записано клеток: %lu, прочитано клеток: %lu\n",
           (unsigned long)written, (unsigned long)loaded);
    printf("записали атрибуты:");
    for (i = 0; i < 16; i++) {
        printf(" %02x", (unsigned)expected[i]);
    }
    printf("\nпрочитали атрибуты:");
    for (i = 0; i < 16; i++) {
        printf(" %02x", (unsigned)actual[i]);
    }
    printf("\n");

    match = (written == 16 && loaded == 16);
    for (i = 0; i < 16 && match; i++) {
        match = expected[i] == actual[i];
    }
    printf(match ? "атрибуты совпадают: чтение/запись работают\n"
                 : "ОШИБКА: атрибуты не совпадают\n");

    Sleep(3000); /* строка с цветными буквами остается на экране */
}

/* ------------------------------------------------------------------ */
/* Задание 2: вывод содержимого файла в новый буфер экрана            */
/* ------------------------------------------------------------------ */

/* открыть файл; если это файл по умолчанию и его нет — создать образец */
static FILE *openExample(const char *path, int create_sample)
{
    FILE *f = fopen(path, "r");
    if (f != NULL || !create_sample) {
        return f;
    }
    f = fopen(path, "wx");
    if (f == NULL) {
        return NULL;
    }
    fputs("Это образец файла text.txt.\n"
          "Буфер заполнен содержимым файла.\n"
          "CreateConsoleScreenBuffer\n"
          "WriteConsoleOutput (Unicode)\n"
          "SetConsoleActiveScreenBuffer\n", f);
    fclose(f);
    return fopen(path, "r");
}

/* UTF-8 -> UTF-16 (WCHAR), возвращает число символов с нулем */
static int decodeUtf8(const char *utf8, wchar_t *wide, int wide_cap)
{
    return MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, wide_cap);
}

static void drawLine(CHAR_INFO *cells, int width, int y,
                             const wchar_t *text, WORD attrs)
{
    int x = 2;
    if (!attrs) attrs = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    while (*text != L'\0' && x < width - 1) {
        cells[y * width + x].Char.UnicodeChar = *text++;
        cells[y * width + x].Attributes = attrs;
        x++;
    }
}

static void showDocument(HANDLE hOut)
{
    const char *path = "text.txt";
    CONSOLE_SCREEN_BUFFER_INFO info;
    COORD size;
    HANDLE hNew;
    CHAR_INFO *cells;
    FILE *f;
    int width, height, y;


    /* CreateConsoleScreenBuffer: создаем новый буфер экрана */
    hNew = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE,
                                     NULL, CONSOLE_TEXTMODE_BUFFER, NULL);
    if (hNew == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "cannot create screen buffer\n");
        return;
    }
    if (!GetConsoleScreenBufferInfo(hNew, &info)) {
        CloseHandle(hNew);
        return;
    }
    width = info.dwSize.X;
    height = info.srWindow.Bottom - info.srWindow.Top + 1;
    size = makePosition((SHORT)width, (SHORT)height);

    cells = (CHAR_INFO *)calloc((size_t)width * (size_t)height,
                                sizeof(CHAR_INFO));
    if (cells == NULL) {
        CloseHandle(hNew);
        return;
    }

    drawLine(cells, width, 0, L"Новый буфер экрана (active)",
                     FOREGROUND_RED | FOREGROUND_GREEN);

    f = openExample(path, 1);
    if (f != NULL) {
        char line[256];
        wchar_t wline[512];
        y = 2;
        while (y < height && fgets(line, sizeof(line), f) != NULL) {
            line[strcspn(line, "\r\n")] = '\0';
            if (decodeUtf8(line, wline, 512) > 0) {
                drawLine(cells, width, y, wline, 0);
            }
            y++;
        }
        fclose(f);
        printf("показан файл: %s\n", path);
    } else {
        static const wchar_t *sample[] = {
            L"Файл text.txt не найден.",
            L"Поместите текстовый файл рядом с программой.",
            L"Это встроенный пример вывода в буфер.",
            NULL
        };
        int i;
        for (i = 0; sample[i] != NULL && i + 2 < height; i++) {
            drawLine(cells, width, 2 + i, sample[i], 0);
        }
    }

    /* WriteConsoleOutput: массив CHAR_INFO -> новый буфер экрана */
    {
        COORD buf_size = size;
        COORD buf_coord = makePosition(0, 0);
        SMALL_RECT region = makeRegion(0, 0, (SHORT)(width - 1),
                                   (SHORT)(height - 1));
        if (!WriteConsoleOutputW(hNew, cells, buf_size, buf_coord, &region)) {
            fprintf(stderr, "WriteConsoleOutputW: %lu\n", GetLastError());
            free(cells);
            CloseHandle(hNew);
            return;
        }
    }

    /* SetConsoleActiveScreenBuffer: новый буфер становится видимым */
    SetConsoleActiveScreenBuffer(hNew);
    Sleep(3000);
    SetConsoleActiveScreenBuffer(hOut);

    free(cells);
    CloseHandle(hNew);
}

/* ------------------------------------------------------------------ */
/* Задание 3: копирование файлов на стандартное устройство вывода     */
/* ------------------------------------------------------------------ */

static int printFile(const char *path, int quiet,
                               const char *progname)
{
    HANDLE in = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (in == INVALID_HANDLE_VALUE) {
        if (!quiet) {
            fprintf(stderr, "%s: cannot open file '%s'\n", progname, path);
        }
        return 1;
    }
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    char buf[4096];
    DWORD n;
    int status = 0;

    for (;;) {
        if (!ReadFile(in, buf, sizeof(buf), &n, NULL)) {
            status = 1;
            break;
        }
        if (!n) break;
        DWORD total = 0;
        while (total < n) {
            DWORD sent = 0;
            if (!WriteFile(out, buf + total, n - total, &sent, NULL) || !sent) {
                status = 1;
                break;
            }
            total += sent;
        }
        if (status) break;
    }
    if (status && !quiet)
        fprintf(stderr, "%s: I/O error '%s'\n", progname, path);
    CloseHandle(in);
    return status;
}

/* режим утилиты: ScreenBuffer.exe [-s] файл… */
static int printFiles(int argc, char **argv)
{
    int quiet = 0;
    int firstFile = 1;
    int status = 0;
    int i;

    if (firstFile < argc && strcmp(argv[firstFile], "-s") == 0) {
        quiet = 1;
        firstFile++;
    }
    if (firstFile >= argc) {
        fprintf(stderr, "usage: %s [-s] file...\n", argv[0]);
        return 1;
    }
    for (i = firstFile; i < argc; i++) {
        if (printFile(argv[i], quiet, argv[0]) != 0) {
            status = 1;
        }
    }
    return status;
}

/* задание 3 в составе демо: копируем существующий файл и пропускаем
 * несуществующий, сначала без -s (ошибка видна), затем с -s (подавлена) */
static void compareModes(void)
{
    const char *sample_name = "mytype_sample.txt";
    HANDLE f = CreateFileA(sample_name, GENERIC_WRITE, 0, NULL,
                           CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    if (f != INVALID_HANDLE_VALUE) {
        const char *text = "Это образец для задания 3.\r\n"
                           "Программа копирует файлы на стандартное\r\n"
                           "устройство вывода.\r\n";
        DWORD w;
        WriteFile(f, text, (DWORD)strlen(text), &w, NULL);
        CloseHandle(f);
    }

    printf("--- без -s (ошибка видна):\n");
    {
        char *argv1[] = { (char *)"ScreenBuffer", (char *)sample_name,
                          (char *)"no_such_file.txt", NULL };
        int rc1 = printFiles(3, argv1);
        printf("--- с -s (ошибка подавлена):\n");
        {
            char *argv2[] = { (char *)"ScreenBuffer", (char *)"-s",
                              (char *)sample_name, (char *)"no_such_file.txt",
                              NULL };
            int rc2 = printFiles(4, argv2);
            printf("коды возврата: без -s = %d, с -s = %d "
                   "(1 — есть пропущенные файлы)\n", rc1, rc2);
        }
    }
    DeleteFileA(sample_name);
}

int main(int argc, char **argv)
{
    HANDLE hOut;

    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    setbuf(stdout, NULL);

    if (argc > 1) {
        return printFiles(argc, argv);
    }

    hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    clearConsole(hOut);

    printf("=== Задание 1: WriteConsoleOutputAttribute / "
           "ReadConsoleOutputAttribute ===\n");
    showPalette(hOut);

    printf("\n=== Задание 2: вывод файла в новый буфер экрана ===\n");
    showDocument(hOut);

    printf("\n=== Задание 3: копирование файлов на стандартный вывод ===\n");
    compareModes();

    printf("\nГотово.\n");
    return 0;
}
