#include "function.h"
#include "tf_log.h"
#include "tf_settings.h"

#if TF_DEV_BUILD

#include <cstdarg>
#include <cstdio>

namespace
{
    int const TF_LOG_LINES = 20000;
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
    log->Lines++;
    va_list arguments;
    va_start(arguments, format);
    vfprintf(log->File, format, arguments);
    va_end(arguments);
    fputc('\n', log->File);
    fflush(log->File);
}

char const* TF_Log_Name(TechnoClass const* techno)
{
    TechnoTypeClass const* type = techno != NULL ? techno->Techno_Type_Class() : NULL;
    return (type != NULL && type->IniName != NULL) ? type->IniName : "<?>";
}

#endif
