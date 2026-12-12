#include <windows.h>
#include <cstdio>

int attachCount = 0;

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{
    (void)reserved;

    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        SetConsoleOutputCP(CP_UTF8);
        DisableThreadLibraryCalls(hModule);
        attachCount++;
        printf("[DllMain] библиотека загружена (загрузок за сеанс: %d)\n", attachCount);
        break;

    case DLL_PROCESS_DETACH:
        printf("[DllMain] библиотека выгружена\n");
        break;
    }

    return TRUE;
}