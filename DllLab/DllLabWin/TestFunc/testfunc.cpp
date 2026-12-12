#include <cstdio>
#include <cstring>
#include <climits>
#include "testfunc.h"

extern int attachCount;   /* определена в dllmain.cpp */

static int checkedResult(long long value)
{
    if (value < INT_MIN || value > INT_MAX) return 0;
    return static_cast<int>(value);
}

void Hello()
{
    printf("Hello from library\n");
}

int Add(int a, int b)
{
    return checkedResult(static_cast<long long>(a) + b);
}

int Sub(int a, int b)
{
    return checkedResult(static_cast<long long>(a) - b);
}

int Mul(int a, int b)
{
    return checkedResult(static_cast<long long>(a) * b);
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
    if (n < 0 || n > 20)
        return 0;
    for (int i = 2; i <= n; i++)
        result *= (unsigned long long)i;
    return result;
}

int GCD(int a, int b)
{
    long long left = a, right = b;
    while (right)
    {
        long long remainder = left % right;
        left = right;
        right = remainder;
    }
    return checkedResult(left < 0 ? -left : left);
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
