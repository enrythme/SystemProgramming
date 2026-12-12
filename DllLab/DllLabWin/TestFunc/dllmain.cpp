#include <windows.h>
#include <cstdio>

/* Глобальные данные библиотеки: у каждого процесса своя копия */
int attachCount = 0;

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        /* не посылать DLL_THREAD_ATTACH/DLL_THREAD_DETACH — экономим вызовы */
        DisableThreadLibraryCalls(hModule);
        SetConsoleOutputCP(CP_UTF8);
        attachCount++;
        printf("[DllMain] библиотека загружена (загрузок за сеанс: %d)\n", attachCount);
        break;
    case DLL_PROCESS_DETACH:
        printf("[DllMain] библиотека выгружена\n");
        break;
    }
    return TRUE;
}
