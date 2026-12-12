/*
 * Родительский процесс — Windows-версия (windows.h)
 *
 * ТЗ: "Разработать две программы, первая из которых создает консольный
 * процесс, а затем пишет и читает данные из виртуальной памяти этого
 * процесса. Адрес виртуальной памяти, по которому дочерний консольный
 * процесс должен записать ответное сообщение, передается этому процессу
 * через командную строку. Программы синхронизируют свой доступ к
 * виртуальной памяти, чтобы корректно передать и получить сообщения."
 *
 * Windows API из лекции (здесь все настоящие вызовы, без аналогов):
 *   CreateProcess          — создание дочернего процесса;
 *   CreateFileMapping      — объект разделяемой памяти (две страницы:
 *                            запрос и ответ);
 *   MapViewOfFileEx        — отображение по заданному виртуальному адресу
 *                            (одинаковому в обоих процессах);
 *   WriteProcessMemory     — запись в память дочернего процесса;
 *   ReadProcessMemory      — чтение из памяти дочернего процесса;
 *   CreateEvent/SetEvent/WaitForSingleObject/WaitForMultipleObjects —
 *                            события синхронизации.
 *
 * Протокол:
 *   1. родитель создает разделяемую память и события;
 *   2. родитель запускает child.exe, передавая адрес страницы ответа
 *      в командной строке;
 *   3. дочерний процесс отображает память по этому адресу и сигнализирует
 *      событие "дочерний процесс запущен";
 *   4. родитель пишет сообщение в память дочернего процесса
 *      (WriteProcessMemory) и сигнализирует "сообщение готово";
 *   5. дочерний процесс читает сообщение, пишет ответ по адресу из
 *      командной строки и сигнализирует "ответ готов";
 *   6. родитель читает ответ (ReadProcessMemory) и сигнализирует
 *      "ответ прочитан";
 *   7. дочерний процесс ждет "ответ прочитан" и только после этого
 *      освобождает память и завершается (иначе выход уничтожает его
 *      адресное пространство до того, как родитель успеет прочитать).
 *
 * Сборка: пустой проект Visual Studio, добавить файл; родителю нужен
 * child.exe рядом с собственным исполняемым файлом (каталог Debug).
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>

#define SHM_NAME "Local\\sp_vm_exchange"
#define EV_CHILD_READY  "Local\\sp_vm_child_ready"
#define EV_MESSAGE_READY "Local\\sp_vm_message_ready"
#define EV_REPLY_READY  "Local\\sp_vm_reply_ready"
/* мьютекс очереди вывода: без него строки обоих процессов перемешиваются */
#define MTX_CONSOLE     "Local\\sp_vm_console_lock"
/* подтверждение, что родитель забрал ответ (иначе child выходит раньше) */
#define EV_REPLY_READ   "Local\\sp_vm_reply_read"

/* Печать в общую консоль только владельцем мьютекса, иначе printf
 * родителя и child идут в одно окно параллельно и текст слипается. */
static HANDLE consoleMutex = NULL;

static void printLocked(const char *fmt, ...)
{
    va_list args;
    if (consoleMutex != NULL) {
        WaitForSingleObject(consoleMutex, INFINITE);
    }
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    if (consoleMutex != NULL) {
        ReleaseMutex(consoleMutex);
    }
}

/* кандидаты на общий виртуальный адрес (все 64 КБ-выровнены) */
static const unsigned long long baseAddresses[] = {
    0x300000000ULL, 0x400000000ULL, 0x500000000ULL
};

int main(int argc, char *argv[])
{
    SYSTEM_INFO systemInfo;
    DWORD pageSize;
    SIZE_T replyOffset;
    SIZE_T mappingSize;
    HANDLE mapping;
    char *view;
    char *request;
    char *reply;
    char childPath[MAX_PATH];
    char *slash;
    char commandLine[320];
    STARTUPINFOA startupInfo;
    PROCESS_INFORMATION processInfo;
    HANDLE childReady;
    HANDLE requestReady;
    HANDLE replyReady;
    HANDLE replyRead;
    HANDLE waitHandles[2];
    DWORD waitResult;
    SIZE_T written;
    SIZE_T bytesRead;
    char message[256];
    char buffer[16384];
    DWORD exitCode;
    size_t i;

    SetConsoleOutputCP(CP_UTF8);
    setbuf(stdout, NULL);
    consoleMutex = CreateMutexA(NULL, FALSE, MTX_CONSOLE);
    printLocked("=== Родительский процесс (pid %lu) ===\n",
         (unsigned long)GetCurrentProcessId());

    GetSystemInfo(&systemInfo);
    pageSize = systemInfo.dwPageSize;
    /* MapViewOfFileEx требует выравнивания по гранулярности аллокации
     * (64 КБ), поэтому страница ответа лежит не через page_size, а через
     * stride — адрес отображения остается 64-КБ выровненным */
    replyOffset = (SIZE_T)systemInfo.dwAllocationGranularity;
    if (replyOffset < (SIZE_T)pageSize) {
        replyOffset = (SIZE_T)pageSize;
    }
    mappingSize = 2 * replyOffset;

    /* 1. объект разделяемой памяти (аналог shm_open/macOS) */
    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
                                 0, (DWORD)mappingSize, SHM_NAME);
    if (mapping == NULL) {
        fprintf(stderr, "[parent] CreateFileMapping: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }

    /* 2. отображение по фиксированному адресу, общему для обоих процессов */
    view = NULL;
    for (i = 0; i < sizeof(baseAddresses) / sizeof(baseAddresses[0]); i++) {
        view = (char *)MapViewOfFileEx(mapping, FILE_MAP_ALL_ACCESS,
                                       0, 0, mappingSize, (LPVOID)baseAddresses[i]);
        if (view != NULL) {
            break;
        }
    }
    if (view == NULL) {
        view = (char *)MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0,
                                     mappingSize);
    }
    if (view == NULL) {
        fprintf(stderr, "[parent] MapViewOfFileEx: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }

    request = view;              /* сюда родитель пишет сообщение */
    reply = view + replyOffset;       /* отсюда родитель ждет ответ */

    printLocked("[parent] разделяемая память отображена: запрос @ %p\n"
         "[parent]                               ответ @ %p  <- этот "
         "адрес получит child\n", (void *)request, (void *)reply);

    /* 3. события синхронизации (CreateEvent) */
    childReady = CreateEventA(NULL, FALSE, FALSE, EV_CHILD_READY);
    requestReady = CreateEventA(NULL, FALSE, FALSE, EV_MESSAGE_READY);
    replyReady = CreateEventA(NULL, FALSE, FALSE, EV_REPLY_READY);
    replyRead = CreateEventA(NULL, FALSE, FALSE, EV_REPLY_READ);
    if (childReady == NULL || requestReady == NULL || replyReady == NULL ||
        replyRead == NULL) {
        fprintf(stderr, "[parent] CreateEvent: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }

    /* 4. исполняемый файл child: рядом с собственным, либо argv[1] */
    if (argc > 1) {
        snprintf(childPath, sizeof(childPath), "%s", argv[1]);
    } else {
        GetModuleFileNameA(NULL, childPath, MAX_PATH);
        slash = strrchr(childPath, '\\');
        if (slash == NULL) {
            slash = strrchr(childPath, '/');
        }
        if (slash == NULL) {
            fprintf(stderr, "[parent] не найден путь к child.exe, "
                            "передайте его первым аргументом\n");
            return 1;
        }
        strcpy(slash + 1, "child.exe");
    }
    if (GetFileAttributesA(childPath) == INVALID_FILE_ATTRIBUTES) {
        fprintf(stderr, "[parent] не найден исполняемый файл child\n"
                        "[parent] соберите проект child и повторите, либо "
                        "передайте путь: %s <путь к child.exe>\n", argv[0]);
        return 1;
    }

    /* 5. создание консольного процесса; адрес — через командную строку */
    snprintf(commandLine, sizeof(commandLine), "\"%s\" 0x%llx",
             childPath, (unsigned long long)(uintptr_t)reply);
    memset(&startupInfo, 0, sizeof(startupInfo));
    startupInfo.cb = sizeof(startupInfo);
    memset(&processInfo, 0, sizeof(processInfo));

    if (!CreateProcessA(NULL, commandLine, NULL, NULL, FALSE, 0, NULL, NULL,
                        &startupInfo, &processInfo)) {
        fprintf(stderr, "[parent] CreateProcess: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }
    printLocked("[parent] создан дочерний процесс (pid %lu), передан адрес %p\n",
         (unsigned long)processInfo.dwProcessId, (void *)reply);

    /* 6. ждем, пока дочерний процесс отобразит память (или завершится) */
    waitHandles[0] = childReady;
    waitHandles[1] = processInfo.hProcess;
    waitResult = WaitForMultipleObjects(2, waitHandles, FALSE, INFINITE);
    if (waitResult != WAIT_OBJECT_0) {
        fprintf(stderr, "[parent] дочерний процесс завершился до "
                        "начала обмена\n");
        return 1;
    }

    /* 7. запись сообщения в память дочернего процесса
     *    (WriteProcessMemory) + SetEvent */
    snprintf(message, sizeof(message),
             "Привет из родительского процесса %lu!",
             (unsigned long)GetCurrentProcessId());
    if (!WriteProcessMemory(processInfo.hProcess, request, message,
                            strlen(message) + 1, &written)) {
        fprintf(stderr, "[parent] WriteProcessMemory: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }
    printLocked("[parent] записано в память другого процесса: \"%s\"\n"
         "[parent] SetEvent (msg_ready)\n", request);
    SetEvent(requestReady);

    /* 8. ждем события ответа (WaitForMultipleObjects) и читаем память
     *    (ReadProcessMemory) */
    printLocked("[parent] WaitForSingleObject (reply_ready)...\n");
    waitHandles[0] = replyReady;
    waitResult = WaitForMultipleObjects(2, waitHandles, FALSE, INFINITE);
    if (waitResult != WAIT_OBJECT_0) {
        fprintf(stderr, "[parent] дочерний процесс завершился без ответа\n");
        return 1;
    }
    memset(buffer, 0, sizeof(buffer));
    if (!ReadProcessMemory(processInfo.hProcess, reply, buffer,
                           pageSize, &bytesRead)) {
        /* отпускаем child, иначе он повиснет в ожидании "ответ прочитан" */
        SetEvent(replyRead);
        fprintf(stderr, "[parent] ReadProcessMemory: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }
    printLocked("[parent] прочитано из памяти другого процесса: \"%s\"\n",
         buffer);
    /* разрешаем child завершаться: ответ уже прочитан */
    SetEvent(replyRead);

    /* 9. завершение дочернего процесса и освобождение ресурсов */
    WaitForSingleObject(processInfo.hProcess, INFINITE);
    GetExitCodeProcess(processInfo.hProcess, &exitCode);
    printLocked("[parent] дочерний процесс завершился (код %lu)\n",
         (unsigned long)exitCode);

    UnmapViewOfFile(view);
    CloseHandle(mapping);
    CloseHandle(childReady);
    CloseHandle(requestReady);
    CloseHandle(replyReady);
    CloseHandle(replyRead);
    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    printLocked("[parent] готово\n");
    if (consoleMutex != NULL) {
        CloseHandle(consoleMutex);
    }
    return 0;
}
