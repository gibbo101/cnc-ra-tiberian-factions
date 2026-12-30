#include "function.h"
#include "tf_log.h"
#include "tf_settings.h"

#if TF_DEV_BUILD

#include <cstdarg>
#include <cstdio>

namespace
{
    int const TF_LOG_LINES = 200000;
    int const TF_LOG_FILES = 16;

    struct OpenLog
    {
        char const* Name;
        FILE* File;
        int Lines;
    };
    OpenLog Logs[TF_LOG_FILES];
    int LogCount = 0;

    OpenLog* Find_Log(char const* name)
    {
        for (int i = 0; i < LogCount; i++) {
            if (strcmp(Logs[i].Name, name) == 0) {
                return &Logs[i];
            }
        }
        if (LogCount == TF_LOG_FILES) {
            return NULL;
        }
        OpenLog& log = Logs[LogCount++];
        char path[MAX_PATH];
        log.Name = name;
        log.File = TF_Documents_Path(name, path, sizeof(path)) ? fopen(path, "a") : NULL;
        if (log.File != NULL) {
            fprintf(log.File, "==== session\n");
        }
        return &log;
    }
} // namespace

void TF_Log(char const* file, char const* format, ...)
{
    OpenLog* log = Find_Log(file);
    if (log == NULL || log->File == NULL || log->Lines >= TF_LOG_LINES) {
        return;
    }
    if (++log->Lines == TF_LOG_LINES) {
        format = "==== full: nothing more is logged until the game restarts";
    }
    va_list arguments;
    va_start(arguments, format);
    vfprintf(log->File, format, arguments);
    va_end(arguments);
    fputc('\n', log->File);
    fflush(log->File);
}

FILE* TF_AI_Diag_File(void)
{
    static FILE* file = NULL;
    static bool tried = false;
    if (!tried) {
        tried = true;
        char const* home = getenv("USERPROFILE");
        char path[MAX_PATH];
        snprintf(path, sizeof(path), "%s/MOD_DEBUG_AI.txt", home != NULL ? home : ".");
        file = fopen(path, "a");
        if (file != NULL) {
            fprintf(file, "=== TF_AI_DIAG v3 (build-choice pool) ===\n");
        }
    }
    return file;
}

void TF_AI_Log(HouseClass const* house, char const* format, ...)
{
    FILE* file = TF_AI_Diag_File();
    if (file == NULL) {
        return;
    }
    fprintf(file, "F%ld H%d AL%d ", (long)Frame, (int)house->Class->House, (int)house->ActLike);
    va_list arguments;
    va_start(arguments, format);
    vfprintf(file, format, arguments);
    va_end(arguments);
    fputc('\n', file);
    fflush(file);
}

char const* TF_Log_Name(TechnoClass const* techno)
{
    TechnoTypeClass const* type = techno != NULL ? techno->Techno_Type_Class() : NULL;
    return (type != NULL && type->IniName != NULL) ? type->IniName : "<?>";
}

#endif
