/*
**	Runs every unit test, or those whose names hold the text given; exits 1 when any fails.
*/
#include "tf_test.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{

    TfTest* First = NULL;
    int Failures = 0;
    char Folder[MAX_PATH];

    void Fail(const char* file, int line)
    {
        const char* name = strrchr(file, '/');
        printf("    %s:%d: ", name != NULL ? name + 1 : file, line);
        Failures++;
    }

    void Make_Folders(char* path)
    {
        for (char* at = strchr(path, '\\'); at != NULL; at = strchr(at + 1, '\\')) {
            *at = 0;
            CreateDirectoryA(path, NULL);
            *at = '\\';
        }
    }

    /*
**	Gives a test a player's folder of its own, numbered, so no test reads what another wrote.
*/
    void Start_Folder(const char* root, int number)
    {
        char profile[MAX_PATH];
        snprintf(profile, sizeof(profile), "USERPROFILE=%s\\%d", root, number);
        putenv(strdup(profile));
        snprintf(Folder, sizeof(Folder), "%s\\Documents\\CnCRemastered", strchr(profile, '=') + 1);
        char inside[MAX_PATH];
        snprintf(inside, sizeof(inside), "%s\\", Folder);
        Make_Folders(inside);
    }

} // namespace

TfTest::TfTest(const char* name, void (*run)(void))
    : Name(name)
    , Run(run)
    , Next(First)
{
    First = this;
}

void TF_Check(bool passed, const char* what, const char* file, int line)
{
    if (!passed) {
        Fail(file, line);
        printf("%s is false\n", what);
    }
}

void TF_Check_Number(long long actual, long long wanted, const char* what, const char* file, int line)
{
    if (actual != wanted) {
        Fail(file, line);
        printf("%s is %lld, not %lld\n", what, actual, wanted);
    }
}

void TF_Check_Text(const char* actual, const char* wanted, const char* what, const char* file, int line)
{
    if (actual == wanted) {
        return;
    }
    if (actual == NULL || wanted == NULL || strcmp(actual, wanted) != 0) {
        Fail(file, line);
        printf("%s is \"%s\", not \"%s\"\n", what, actual != NULL ? actual : "NULL", wanted != NULL ? wanted : "NULL");
    }
}

void TF_Check_Text(const wchar_t* actual, const char* wanted, const char* what, const char* file, int line)
{
    char text[512];
    WideCharToMultiByte(CP_UTF8, 0, actual, -1, text, sizeof(text), NULL, NULL);
    TF_Check_Text(text, wanted, what, file, line);
}

const char* TF_Test_Folder(void)
{
    return Folder;
}

void TF_Test_Write(const char* name, const char* text)
{
    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\%s", Folder, name);
    Make_Folders(path);
    FILE* file = fopen(path, "wb");
    if (file != NULL) {
        fwrite(text, 1, strlen(text), file);
        fclose(file);
    }
}

extern "C" int wmain(int argc, wchar_t** argv)
{
    char root[MAX_PATH], wanted[64] = "";
    GetTempPathA(sizeof(root) - 32, root);
    // The first number free: Windows gives a process id out again, and a folder used before isn't empty.
    char* end = root + strlen(root);
    for (int run = 1; run == 1 || GetLastError() == ERROR_ALREADY_EXISTS; run++) {
        snprintf(end, 32, "tf_tests-%d", run);
        if (CreateDirectoryA(root, NULL)) {
            break;
        }
    }
    if (argc > 1) {
        WideCharToMultiByte(CP_UTF8, 0, argv[1], -1, wanted, sizeof(wanted), NULL, NULL);
    }
    int ran = 0, failed = 0;
    for (TfTest* test = First; test != NULL; test = test->Next) {
        if (strstr(test->Name, wanted) == NULL) {
            continue;
        }
        Start_Folder(root, ran++);
        Failures = 0;
        test->Run();
        if (Failures > 0) {
            printf("FAIL  %s\n", test->Name);
            failed++;
        }
        fflush(stdout);
    }
    printf("%d tests, %d failed\n", ran, failed);
    fflush(stdout);
    // The mod's own exit handlers expect the launcher, so the program ends without running them.
    TerminateProcess(GetCurrentProcess(), ran == 0 || failed > 0 ? 1 : 0);
    return 1;
}
