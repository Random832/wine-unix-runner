#include <windows.h>
#include <unistd.h>

extern HANDLE hStdin;
extern HANDLE ptyHandle;

// input console has already been put in raw mode by caller

void sendInput(char *str) {
	int len = strlen(str);
	DWORD r;
	WriteFile(ptyHandle, str, len, &r, 0);
}

void handleKey(KEY_EVENT_RECORD *key) {
	if(!key->bKeyDown) return;

	switch(key->wVirtualKeyCode) {
		//case VK_UP: sendInput("\033[A"); return;
		//case VK_DOWN: sendInput("\033[B"); return;
		//case VK_RIGHT: sendInput("\033[C"); return;
		//case VK_LEFT: sendInput("\033[D"); return;
		//case VK_INSERT: sendInput("\033[2~"); return;
		//case VK_DELETE: sendInput("\033[3~"); return;
		//case VK_HOME: sendInput("\033[H"); return;
		//case VK_END: sendInput("\033[F"); return;
		//case VK_PRIOR: sendInput("\033[5~"); return;
		//case VK_NEXT: sendInput("\033[6~"); return;
		//case VK_BACK: sendInput("\177"); return;
		default: {
			wchar_t wc = key->uChar.UnicodeChar;
			// TODO handle surrogates?
			if(!wc) return;
			char utf[MB_CUR_MAX];
			int n = wctomb(utf, wc);
			DWORD r;
			WriteFile(ptyHandle, utf, n, &r, NULL);
		}
	}
}


extern int debug_printf(char *format, ...);

extern int setSize(COORD *fallbackSize);
void handleSize(WINDOW_BUFFER_SIZE_RECORD *data) {
	setSize(&(data->dwSize));
}

DWORD WINAPI input_handler_thread(LPVOID) {
	DWORD mode;
	INPUT_RECORD buf[8];
	DWORD n;
	for(;;) {
		ReadConsoleInputW(hStdin, buf, 8, &n);
		for(int i=0; i<n; i++) {
			if(buf[i].EventType == KEY_EVENT)
				handleKey(&buf[i].Event.KeyEvent);
			if(buf[i].EventType == WINDOW_BUFFER_SIZE_EVENT)
				handleSize(&buf[i].Event.WindowBufferSizeEvent);
		}
	}
}
