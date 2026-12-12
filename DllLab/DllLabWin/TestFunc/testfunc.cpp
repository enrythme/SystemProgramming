#include <cstdio>
#include <cstring>
#include "testfunc.h"

extern int attachCount;   /* определена в dllmain.cpp */

void Hello()
{
    printf("Hello from library\n");
}

int Add(int a, int b)
{
    return a + b;
}

int Sub(int a, int b)
{
    return a - b;
}

int Mul(int a, int b)
{
    return a * b;
}

double Div(int a, int b)
{
    if (b == 0)
    {
        printf("[DLL] Div: деление на ноль!\n");
        return 0.0;
    }
    return (double)a / b;
}

unsigned long long Factorial(int n)
{
    unsigned long long result = 1;
    if (n < 0)
        return 0;
    for (int i = 2; i <= n; i++)
        result *= (unsigned long long)i;
    return result;
}

int GCD(int a, int b)
{
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b)
    {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

void ReverseString(char* str)
{
    if (!str)
        return;
    size_t n = strlen(str);
    for (size_t i = 0; i < n / 2; i++)
    {
        char t = str[i];
        str[i] = str[n - 1 - i];
        str[n - 1 - i] = t;
    }
}

int GetLoadCount()
{
    return attachCount;
}

void Goodbye()
{
    printf("Goodbye from library (вызов по ординалу)\n");
}
