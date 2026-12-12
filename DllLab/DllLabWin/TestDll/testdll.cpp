#include <windows.h>
#include <cstdio>
#include <cstring>

/* Указатели на функции библиотеки (для явной загрузки) */
typedef void               (*MessageFunction)();
typedef int                (*IntegerOperation)(int, int);
typedef double             (*DivisionFunction)(int, int);
typedef unsigned long long (*FactorialFunction)(int);
typedef void               (*StringFunction)(char*);
typedef int                (*CounterFunction)();

/* Путь к TestFunc.dll рядом с собственным exe-файлом */
static bool buildLibraryPath(char* out, size_t size, const char* name)
{
    DWORD length = GetModuleFileNameA(NULL, out, (DWORD)size);
    if (!length || length >= size) return false;
    char* slash = strrchr(out, '\\');
    if (!slash)
        slash = strrchr(out, '/');
    if (slash)
        slash[1] = '\0';
    else
        return false;
    if (strlen(out) + strlen(name) >= size) return false;
    return strcat_s(out, size, name) == 0;
}

int main()
{
    SetConsoleOutputCP(CP_UTF8);

    char lib[MAX_PATH], missing[MAX_PATH];
    if (!buildLibraryPath(lib, sizeof(lib), "TestFunc.dll") ||
        !buildLibraryPath(missing, sizeof(missing), "Missing.dll")) return 1;

    printf("=== Явная (run-time) загрузка DLL ===\n");

    /* --- Тест 1: загрузка и вызов Hello --- */
    printf("\n--- Тест 1: LoadLibrary + вызов Hello ---\n");
    HMODULE h = LoadLibraryA(lib);
    if (!h)
    {
        printf("Ошибка: не найден файл библиотеки (код %lu)\n", GetLastError());
        return 1;
    }
    MessageFunction hello = (MessageFunction)GetProcAddress(h, "Hello");
    if (hello)
        hello();
    else
        printf("Ошибка: в библиотеке нет функции Hello\n");

    /* --- Тест 2: функции с параметрами и возвращаемым значением --- */
    printf("\n--- Тест 2: математические функции ---\n");
    IntegerOperation add = (IntegerOperation)GetProcAddress(h, "Add");
    IntegerOperation sub = (IntegerOperation)GetProcAddress(h, "Sub");
    IntegerOperation mul = (IntegerOperation)GetProcAddress(h, "Mul");
    IntegerOperation gcd = (IntegerOperation)GetProcAddress(h, "GCD");
    DivisionFunction      div = (DivisionFunction)GetProcAddress(h, "Div");
    FactorialFunction    fact = (FactorialFunction)GetProcAddress(h, "Factorial");
    if (add && sub && mul && gcd && div && fact)
    {
        printf("Add(7, 5)       = %d\n", add(7, 5));
        printf("Sub(7, 5)       = %d\n", sub(7, 5));
        printf("Mul(7, 5)       = %d\n", mul(7, 5));
        printf("Div(7, 5)       = %.2f\n", div(7, 5));
        printf("Div(7, 0)       = %.2f\n", div(7, 0));
        printf("GCD(48, 18)     = %d\n", gcd(48, 18));
        printf("Factorial(10)   = %llu\n", fact(10));
    }
    else
        printf("Ошибка: не найдены математические функции\n");

    /* --- Тест 3: работа со строкой в адресном пространстве процесса --- */
    printf("\n--- Тест 3: ReverseString ---\n");
    StringFunction reverse = (StringFunction)GetProcAddress(h, "ReverseString");
    char text[] = "dinamicheskaya biblioteka";
    if (reverse)
    {
        printf("исходная:  %s\n", text);
        reverse(text);
        printf("перевёрнутая: %s\n", text);
    }

    /* --- Тест 4: вызов функции по ординалу (экспорт через .def) --- */
    printf("\n--- Тест 4: вызов по ординалу 100 ---\n");
    MessageFunction goodbyeByOrdinal = (MessageFunction)GetProcAddress(h, MAKEINTRESOURCEA(100));
    if (goodbyeByOrdinal)
        goodbyeByOrdinal();
    else
        printf("Ошибка: функция с ординалом 100 не найдена\n");
    if (!GetProcAddress(h, "Goodbye"))
        printf("по имени Goodbye не находится — экспорт NONAME (код %lu)\n", GetLastError());

    /* --- Тест 5: повторная загрузка, счётчик ссылок, глобальные данные --- */
    printf("\n--- Тест 5: повторная LoadLibrary ---\n");
    CounterFunction readAttachCount = (CounterFunction)GetProcAddress(h, "GetLoadCount");
    HMODULE h2 = LoadLibraryA(lib);   /* DllMain повторно НЕ вызывается — только +1 к счётчику ссылок */
    if (!h2) {
        FreeLibrary(h);
        return 1;
    }
    printf("h == h2: %s (модуль один и тот же)\n", h == h2 ? "да" : "нет");
    if (readAttachCount)
        printf("GetLoadCount() = %d\n", readAttachCount());
    FreeLibrary(h2);

    HMODULE hm = GetModuleHandleA("TestFunc.dll");
    printf("GetModuleHandle: модуль %s\n", hm ? "загружен в процесс" : "не загружен");

    FreeLibrary(h);   /* последняя ссылка — DLL выгружается, DllMain: PROCESS_DETACH */
    printf("после FreeLibrary: GetModuleHandle = %s\n",
           GetModuleHandleA("TestFunc.dll") ? "ещё загружен" : "NULL (выгружен)");

    /* --- Тест 6: ошибка — нет файла библиотеки --- */
    printf("\n--- Тест 6: нет файла библиотеки ---\n");
    HMODULE hb = LoadLibraryA(missing);
    if (!hb)
        printf("Ошибка: не найден файл библиотеки (код %lu)\n", GetLastError());

    /* --- Тест 7: ошибка — нет функции в библиотеке --- */
    printf("\n--- Тест 7: нет функции в библиотеке ---\n");
    if (hb) FreeLibrary(hb);
    hb = LoadLibraryA(lib);
    if (hb)
    {
        if (!GetProcAddress(hb, "NoSuchFunction"))
            printf("Ошибка: в библиотеке нет функции NoSuchFunction (код %lu)\n", GetLastError());
        FreeLibrary(hb);
    }

    printf("\n=== Конец работы ===\n");
    return 0;
}
