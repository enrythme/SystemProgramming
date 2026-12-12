#pragma once

/* Макрос экспорта/импорта функций библиотеки.
 * При сборке DLL в проекте определён TESTFUNC_EXPORTS — функции экспортируются.
 * При сборке приложения-клиента (TestImp) макрос не определён — функции импортируются. */
#ifdef TESTFUNC_EXPORTS
#define TF_API extern "C" __declspec(dllexport)
#else
#define TF_API extern "C" __declspec(dllimport)
#endif

/* Задание 1: набор экспортируемых функций */
TF_API void               Hello();
TF_API int                Add(int a, int b);
TF_API int                Sub(int a, int b);
TF_API int                Mul(int a, int b);
TF_API double             Div(int a, int b);
TF_API unsigned long long Factorial(int n);
TF_API int                GCD(int a, int b);
TF_API void               ReverseString(char* str);

/* Задание 2: доступ к глобальным данным библиотеки (счётчик загрузок из DllMain) */
TF_API int                GetLoadCount();

/* Задание 3: функция НЕ помечена dllexport — экспортируется только через
 * testfunc.def и только по ординалу 100 (NONAME), по имени не находится. */
extern "C" void Goodbye();
