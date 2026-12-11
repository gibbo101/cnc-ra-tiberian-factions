#include "function.h"
#include "tf_start_probe.h"
#include "tf_settings.h"

#if TF_DEV_BUILD
#include <cstdarg>
#include <cstdio>

namespace {

const int PROBE_FRAMES = 900;
const int SUMMARY_EVERY = 150;
volatile LONG Lines = 0;

int Advances = -1;
double MatchStartMs = 0.0;
double LastBeginMs = 0.0;
double BeginMs = 0.0;
double MaxInterval = 0.0, MaxDuration = 0.0, SumInterval = 0.0, SumDuration = 0.0;
int MaxIntervalAt = 0, MaxDurationAt = 0, SlowCount = 0;
char Slow[512];
double SfxMs = 0.0;
int SfxCount = 0;

const char* Exe_Name(void)
{
    static char name[64] = "";
    if (name[0] == 0) {
        char exe[MAX_PATH] = "";
        GetModuleFileNameA(NULL, exe, sizeof(exe));
        const char* base = strrchr(exe, '\\');
        snprintf(name, sizeof(name), "%s", (base != NULL) ? base + 1 : exe);
    }
    return name;
}

void Reset_Window(void)
{
    MaxInterval = MaxDuration = SumInterval = SumDuration = 0.0;
    MaxIntervalAt = MaxDurationAt = SlowCount = 0;
    Slow[0] = 0;
    SfxMs = 0.0;
    SfxCount = 0;
}

} // namespace

double TF_Probe_Now_Ms(void)
{
    static LARGE_INTEGER freq = {};
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
}

// Appends one line to tf_start_lag.log, tagged with the process and the time; 4000 lines a process at most.
void TF_Probe_Log(const char* fmt, ...)
{
    if (InterlockedIncrement(&Lines) > 4000) {
        return;
    }
    char path[MAX_PATH];
    if (!TF_Documents_Path("tf_start_lag.log", path, sizeof(path))) {
        return;
    }
    FILE* f = fopen(path, "a");
    if (f == NULL) {
        return;
    }
    SYSTEMTIME st;
    GetLocalTime(&st);
    fprintf(f, "%02d:%02d:%02d.%03d %s[%lu] t%lu ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, Exe_Name(),
            GetCurrentProcessId(), GetCurrentThreadId());
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}

// Starts the per-advance timing window for a new match.
void TF_Probe_Match_Start(void)
{
    Advances = 0;
    MatchStartMs = TF_Probe_Now_Ms();
    LastBeginMs = 0.0;
    Reset_Window();
}

void TF_Probe_Frame_Begin(void)
{
    if (Advances < 0 || Advances >= PROBE_FRAMES) {
        return;
    }
    BeginMs = TF_Probe_Now_Ms();
    if (Advances == 0) {
        TF_Probe_Log("first advance %.1f ms after start-instance returned, Frame=%d", BeginMs - MatchStartMs,
                     (int)Frame);
    } else {
        double interval = BeginMs - LastBeginMs;
        SumInterval += interval;
        if (interval > MaxInterval) {
            MaxInterval = interval;
            MaxIntervalAt = Advances;
        }
        if (interval > 150.0 && SlowCount < 12) {
            size_t len = strlen(Slow);
            snprintf(Slow + len, sizeof(Slow) - len, " gap#%d=%.0f", Advances, interval);
            SlowCount++;
        }
    }
    LastBeginMs = BeginMs;
}

// Ends one advance; every SUMMARY_EVERY advances writes a line of interval and duration figures.
void TF_Probe_Frame_End(void)
{
    if (Advances < 0 || Advances >= PROBE_FRAMES) {
        return;
    }
    double duration = TF_Probe_Now_Ms() - BeginMs;
    SumDuration += duration;
    if (duration > MaxDuration) {
        MaxDuration = duration;
        MaxDurationAt = Advances;
    }
    if (duration > 30.0 && SlowCount < 12) {
        size_t len = strlen(Slow);
        snprintf(Slow + len, sizeof(Slow) - len, " dur#%d=%.0f", Advances, duration);
        SlowCount++;
    }
    Advances++;
    if (Advances % SUMMARY_EVERY == 0) {
        TF_Probe_Log("advances %d-%d (Frame %d): interval avg %.1f max %.1f @%d | duration avg %.2f max %.1f @%d | "
                     "sfx log %d writes %.1f ms |%s",
                     Advances - SUMMARY_EVERY, Advances - 1, (int)Frame, SumInterval / SUMMARY_EVERY, MaxInterval,
                     MaxIntervalAt, SumDuration / SUMMARY_EVERY, MaxDuration, MaxDurationAt, SfxCount, SfxMs, Slow);
        Reset_Window();
    }
}

void TF_Probe_Sfx_Log_Ms(double ms)
{
    SfxMs += ms;
    SfxCount++;
}

#endif
