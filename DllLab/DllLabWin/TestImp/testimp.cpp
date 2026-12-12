#include <windows.h>
#include <cstdio>
#include "testfunc.h"   /* объявления с __declspec(dllimport) */

/* Неявная (load-time) загрузка: загрузчик Windows сам находит TestFunc.dll
 * и загружает её ещё до входа в main, потому что exe слинкован с TestFunc.lib.
 * Никаких LoadLibrary/GetProcAddress в коде нет — функции вызываются напрямую. */

int main()
{
    SetConsoleOutputCP(CP_UTF8);

    printf("=== Неявная (load-time) загрузка DLL ===\n");
    printf("Загрузчик Windows поднял TestFunc.dll до старта main\n\n");

    Hello();
    printf("Add(2, 3)     = %d\n", Add(2, 3));
    printf("Mul(6, 7)     = %d\n", Mul(6, 7));
    printf("Div(10, 4)    = %.2f\n", Div(10, 4));
    printf("GCD(56, 42)   = %d\n", GCD(56, 42));
    printf("Factorial(12) = %llu\n", Factorial(12));

    char text[] = "neYavnaya zagruzka";
    printf("строка: %s -> ", text);
    ReverseString(text);
    printf("%s\n", text);

    printf("GetLoadCount() = %d\n", GetLoadCount());

    printf("\nПри завершении процесса DLL выгрузится автоматически (см. сообщение DllMain)\n");
    return 0;
}
