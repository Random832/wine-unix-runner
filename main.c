#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>

#include "bridge.h"

HANDLE hStdout, hStdin, hDebugLog;
HANDLE ptyHandle;
volatile int finished = 0;

extern DWORD WINAPI input_handler_thread(LPVOID);

int debug_printf(char *format, ...) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(buffer, sizeof(buffer), format, args);
	if(n > 256) n = 256;
    va_end(args);
	DWORD r;
    WriteFile(hDebugLog, buffer, n, &r, NULL);
}

int setSize(COORD *fallbackSize) {
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	if(GetConsoleScreenBufferInfo(hStdout, &csbi)) {
		COORD result;
		result.X = csbi.dwSize.X;
		result.Y = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
		ResizePty(ptyHandle, &result);
	} else if(fallbackSize) {
		// from input record, doesn't reflect window
		ResizePty(ptyHandle, fallbackSize);
	}
}

int main(int argc, char *argv[]) {
	hDebugLog = CreateFileA("debug.log", FILE_APPEND_DATA, FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	AllocConsole();
	hStdout = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
	hStdin = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
	//hStdout = GetStdHandle(STD_INPUT_HANDLE);
	//hStdin = GetStdHandle(STD_OUTPUT_HANDLE);

	char *sh_args[] = {"sh", 0};

	SpawnUnixProcessInPty(sh_args[0], sh_args, &ptyHandle, NULL, NULL);

	DWORD imode, omode, icp, ocp;
	GetConsoleMode(hStdin, &imode);
	GetConsoleMode(hStdout, &omode);
	icp = GetConsoleCP();
	ocp = GetConsoleOutputCP();
	SetConsoleCtrlHandler(NULL, TRUE);

	SetConsoleMode(hStdin, imode
			& ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT | ENABLE_INSERT_MODE)
			| ENABLE_WINDOW_INPUT | ENABLE_VIRTUAL_TERMINAL_INPUT);
	SetConsoleMode(hStdout, omode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN);
	SetConsoleCP(65001);
	SetConsoleOutputCP(65001);

	setSize(0);

	HANDLE hThread = CreateThread(NULL, 0, input_handler_thread, NULL, 0, NULL);

	HANDLE hTtyLog = CreateFileA("ttyout.log", FILE_APPEND_DATA, FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

	for(;;) {
		extern void tputc(char);
		char buf[512];
		DWORD n;
		if(ReadFile(ptyHandle, buf, 512, &n, NULL) && n >= 0) {
			DWORD r;
			WriteFile(hTtyLog, buf, n, &r, NULL);
			//printf("read \"%.*s\"\n", (int)n, buf);
			WriteConsoleA(hStdout, buf, n, &r, NULL);
			Sleep(10);
			/*
			for(int i=0; i<n; i++) {
				tputc(buf[i]);
			}
			*/
		} else {
			break;
		}
	}
	TerminateThread(hThread, 0);
	CloseHandle(ptyHandle);
	CloseHandle(hTtyLog);
	CloseHandle(hDebugLog);
	SetConsoleMode(hStdin, imode);
	SetConsoleMode(hStdout, omode);
	SetConsoleCP(icp);
	SetConsoleOutputCP(ocp);
    return 0;
}
