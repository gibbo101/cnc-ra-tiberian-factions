#ifndef TF_START_PROBE_H
#define TF_START_PROBE_H

#if TF_DEV_BUILD
double TF_Probe_Now_Ms(void);
void TF_Probe_Log(const char* fmt, ...);
void TF_Probe_Match_Start(void);
void TF_Probe_Frame_Begin(void);
void TF_Probe_Frame_End(void);
void TF_Probe_Sfx_Log_Ms(double ms);
#endif

#endif
