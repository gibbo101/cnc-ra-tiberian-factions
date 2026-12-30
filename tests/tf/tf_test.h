#ifndef TF_TEST_H
#define TF_TEST_H

#include <stddef.h>

/*
**	A test: TF_TEST(name) { ... CHECK(...); }. Every test in the program is found and run by itself.
*/
class TfTest
{
public:
    TfTest(const char* name, void (*run)(void));

    const char* Name;
    void (*Run)(void);
    TfTest* Next;
};

#define TF_TEST(name)                                                                                                  \
    static void name(void);                                                                                            \
    static TfTest name##_test(#name, name);                                                                            \
    static void name(void)

/*
**	Each reports a failure with its file and line, and lets the test go on.
*/
#define CHECK(condition)           TF_Check((condition), #condition, __FILE__, __LINE__)
#define CHECK_EQ(actual, wanted)   TF_Check_Number((long long)(actual), (long long)(wanted), #actual, __FILE__, __LINE__)
#define CHECK_TEXT(actual, wanted) TF_Check_Text((actual), (wanted), #actual, __FILE__, __LINE__)

void TF_Check(bool passed, const char* what, const char* file, int line);
void TF_Check_Number(long long actual, long long wanted, const char* what, const char* file, int line);
void TF_Check_Text(const char* actual, const char* wanted, const char* what, const char* file, int line);
void TF_Check_Text(const wchar_t* actual, const char* wanted, const char* what, const char* file, int line);

/*
**	The folder the running test may write in, empty as the test starts; it is also the player's Documents/CnCRemastered.
*/
const char* TF_Test_Folder(void);

/*
**	Writes a text file into the test's folder, making the folders `name` goes through.
*/
void TF_Test_Write(const char* name, const char* text);

#endif
