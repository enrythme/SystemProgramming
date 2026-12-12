# Лабораторная «Динамические библиотеки (DLL)» — Windows

Расширенный вариант лабы `DllLab` из репозитория Systemprog-main.
Решение Visual Studio (toolset v143, Windows SDK 10, x64/Win32).

## Структура

```
DllLabWin/
├── DllLab.sln          — решение из трёх проектов
├── TestFunc/           — DLL с функциями
│   ├── dllmain.cpp     — DllMain: события, DisableThreadLibraryCalls, счётчик загрузок
│   ├── testfunc.h      — объявления функций, макрос TF_API (dllexport/dllimport)
│   ├── testfunc.cpp    — Hello, Add, Sub, Mul, Div, Factorial, GCD, ReverseString, GetLoadCount, Goodbye
│   └── testfunc.def    — экспорт Goodbye по ординалу 100 без имени (NONAME)
├── TestDll/            — явная (run-time) загрузка: LoadLibrary/GetProcAddress/FreeLibrary
│   └── testdll.cpp     — 7 тестов (см. ниже)
└── TestImp/            — неявная (load-time) загрузка через .lib и заголовок
    └── testimp.cpp
```

## Какое задание где реализовано

| № | Задание | Где |
|---|---------|-----|
| 1 | Создать DLL с экспортируемыми функциями (`extern "C" __declspec(dllexport)`) | `TestFunc/testfunc.h`, `testfunc.cpp` |
| 2 | DllMain: обработка `DLL_PROCESS_ATTACH/DETACH`, `DisableThreadLibraryCalls`, глобальные данные DLL (счётчик загрузок) | `TestFunc/dllmain.cpp` |
| 3 | Экспорт через .def-файл; экспорт функции только по ординалу (`@100 NONAME`) | `TestFunc/testfunc.def` |
| 4 | Явная загрузка DLL во время выполнения (`LoadLibraryA`, `GetProcAddress`, `FreeLibrary`) | `TestDll/testdll.cpp`, тесты 1–3 |
| 5 | Получение функции по ординалу (`MAKEINTRESOURCEA(100)`) | `TestDll/testdll.cpp`, тест 4 |
| 6 | Повторная загрузка: счётчик ссылок, `GetModuleHandle`, глобальное состояние DLL | `TestDll/testdll.cpp`, тест 5 |
| 7 | Обработка ошибок: нет файла библиотеки (код 126), нет функции (код 127) | `TestDll/testdll.cpp`, тесты 6–7 |
| 8 | Неявная (load-time) загрузка: линковка с .lib, вызовы напрямую | `TestImp/testimp.cpp` |

## Сборка

1. Открыть `DllLab.sln` в Visual Studio 2022.
2. Собрать конфигурацию Debug (или Release), платформа x64.
3. Готовые файлы — в `DllLabWin\bin\x64\Debug\`:
   `TestFunc.dll`, `TestDll.exe`, `TestImp.exe` (лежат в одном каталоге,
   поэтому DLL находится и при явной, и при неявной загрузке).

## Запуск

- `TestDll.exe` — последовательно выполняет 7 тестов явной загрузки;
  в выводе видны сообщения `DllMain` о загрузке/выгрузке библиотеки.
- `TestImp.exe` — вызывает функции напрямую; `DllMain` срабатывает
  ещё до входа в `main` (библиотеку поднимает загрузчик Windows),
  а сообщение о выгрузке — после завершения `main`.

## Проверка экспорта (без запуска)

```
dumpbin /exports bin\x64\Debug\TestFunc.dll
```

В таблице: 9 функций по именам + ординал 100 без имени (`Goodbye`).
