/*
 * Дочерний процесс — Windows-версия (windows.h)
 *
 * Запускается родительским процессом (parent.exe) через CreateProcess.
 * argv[1] содержит адрес виртуальной памяти, по которому этот процесс
 * должен записать ответное сообщение (адрес передан через командную
 * строку, как требует задание).
 *
 * Логика:
 *   1. открыть объект разделяемой памяти (OpenFileMapping) и отобразить
 *      его по адресу из командной строки — MapViewOfFileEx, поэтому
 *      виртуальный адрес страницы совпадает с адресом в родительском
 *      процессе, а физически это одна и та же память;
 *   2. открыть события синхронизации (OpenEvent);
 *   3. сигнализировать "дочерний процесс запущен";
 *   4. ждать "сообщение готово", прочитать сообщение;
 *   5. записать ответ по адресу из командной строки и сигнализировать
 *      "ответ готов";
 *   6. ждать подтверждения "ответ прочитан" — только после него
 *      освобождать память и завершаться: иначе выход уничтожает адресное
 *      пространство раньше, чем родитель выполнит ReadProcessMemory.
 */

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>

#define SHM_NAME "Local\\sp_vm_exchange"
#define EV_CHILD_READY  "Local\\sp_vm_child_ready"
#define EV_MESSAGE_READY "Local\\sp_vm_message_ready"
#define EV_REPLY_READY  "Local\\sp_vm_reply_ready"
/* мьютекс очереди вывода, общий с родительским процессом */
#define MTX_CONSOLE     "Local\\sp_vm_console_lock"
/* подтверждение от родителя, что ответ прочитан (см. протокол) */
#define EV_REPLY_READ   "Local\\sp_vm_reply_read"

/* Печать в общую консоль только владельцем мьютекса, иначе printf
 * родителя и child идут в одно окно параллельно и текст слипается. */
static HANDLE consoleMutex = NULL;

static void printLocked(const char *fmt, ...)
{
    va_list args;
    if (consoleMutex != NULL) {
        DWORD wait = WaitForSingleObject(consoleMutex, 10000);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) return;
    }
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    if (consoleMutex != NULL) {
        ReleaseMutex(consoleMutex);
    }
}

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
    uintptr_t replyAddress;
    HANDLE childReady;
    HANDLE requestReady;
    HANDLE replyReady;
    HANDLE replyRead;

    SetConsoleOutputCP(CP_UTF8);
    setbuf(stdout, NULL);
    /* родитель создает этот мьютекс до CreateProcess, открываем первым делом */
    consoleMutex = OpenMutexA(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE,
                              MTX_CONSOLE);
    printLocked("=== Дочерний процесс (pid %lu) ===\n",
         (unsigned long)GetCurrentProcessId());

    /* 1. адрес страницы ответа получен через командную строку */
    if (argc < 2) {
        fprintf(stderr,
                "[child] эту программу не запускают самостоятельно:\n"
                "[child] её запускает родительский процесс (parent.exe),\n"
                "[child] передавая адрес страницы ответа через командную "
                "строку.\n"
                "[child] запустите parent — дочерний процесс создастся "
                "автоматически.\n");
        return 1;
    }
    char *end;
    unsigned long long parsed = strtoull(argv[1], &end, 0);
    replyAddress = (uintptr_t)parsed;
    if (argv[1][0] == '-' || *end || !replyAddress || parsed > UINTPTR_MAX) {
        fprintf(stderr, "[child] некорректный адрес: %s\n", argv[1]);
        return 1;
    }
    printLocked("[child] адрес из командной строки: 0x%llx\n",
         (unsigned long long)replyAddress);

    GetSystemInfo(&systemInfo);
    pageSize = systemInfo.dwPageSize;
    /* выравнивание по гранулярности аллокации (64 КБ), как у родителя */
    replyOffset = (SIZE_T)systemInfo.dwAllocationGranularity;
    if (replyOffset < (SIZE_T)pageSize) {
        replyOffset = (SIZE_T)pageSize;
    }
    mappingSize = 2 * replyOffset;
    if (replyAddress <= replyOffset || replyAddress % replyOffset != 0) return 1;

    /* 2. общая страница по адресу из командной строки */
    mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, SHM_NAME);
    if (mapping == NULL) {
        fprintf(stderr, "[child] OpenFileMapping: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }
    view = (char *)MapViewOfFileEx(mapping, FILE_MAP_ALL_ACCESS,
                                   0, 0, mappingSize,
                                   (LPVOID)(replyAddress - (uintptr_t)replyOffset));
    if (view == NULL) {
        fprintf(stderr, "[child] MapViewOfFileEx: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }
    CloseHandle(mapping);

    request = view;              /* сообщение родителя */
    reply = view + replyOffset;       /* сюда пишем ответ */

    printLocked("[child] страница запроса отображена @ %p\n"
         "[child] страница ответа   отображена @ %p "
         "(совпадает с адресом родителя)\n", (void *)request, (void *)reply);

    /* 3. события синхронизации */
    childReady = OpenEventA(EVENT_MODIFY_STATE, FALSE, EV_CHILD_READY);
    requestReady = OpenEventA(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE,
                               EV_MESSAGE_READY);
    replyReady = OpenEventA(EVENT_MODIFY_STATE, FALSE, EV_REPLY_READY);
    replyRead = OpenEventA(SYNCHRONIZE, FALSE, EV_REPLY_READ);
    if (childReady == NULL || requestReady == NULL ||
        replyReady == NULL || replyRead == NULL) {
        fprintf(stderr, "[child] OpenEvent: %lu\n",
                (unsigned long)GetLastError());
        return 1;
    }

    /* 4. родитель может начинать обмен */
    if (!SetEvent(childReady)) return 1;

    /* 5. ждем сообщение и читаем память */
    printLocked("[child] WaitForSingleObject (msg_ready)...\n");
    if (WaitForSingleObject(requestReady, 10000) != WAIT_OBJECT_0) return 1;
    if (!memchr(request, 0, pageSize)) return 1;
    printLocked("[child] прочитано из памяти другого процесса: \"%s\"\n",
         request);

    /* 6. ответ записываем по адресу из командной строки */
    snprintf(reply, pageSize, "Ответ из дочернего процесса %lu!",
             (unsigned long)GetCurrentProcessId());
    printLocked("[child] записан ответ: \"%s\"\n"
         "[child] SetEvent (replyReady)\n", reply);
    if (!SetEvent(replyReady)) return 1;

    /* 6. ждем подтверждение, что родитель прочитал ответ, и только потом
     *    освобождаем память: если завершиться раньше, ReadProcessMemory
     *    родителя получит ERROR_PARTIAL_COPY (код 299) */
    if (replyRead != NULL) {
        if (WaitForSingleObject(replyRead, 10000) != WAIT_OBJECT_0) return 1;
    }

    /* 7. освобождение ресурсов */
    UnmapViewOfFile(view);
    CloseHandle(childReady);
    CloseHandle(requestReady);
    CloseHandle(replyReady);
    if (replyRead != NULL) {
        CloseHandle(replyRead);
    }
    if (consoleMutex != NULL) {
        CloseHandle(consoleMutex);
    }
    return 0;
}
