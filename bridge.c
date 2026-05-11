#include <windows.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <stdio.h>

#include "bridge.h"

// cannot define needed _XOPEN_SOURCE because it fucks up the windows headers
extern int posix_openpt(int);
extern int grantpt(int);
extern int unlockpt(int);
extern char *ptsname(int);

// they made it fucking impossible to figure out how to include the damn header
extern NTSYSAPI NTSTATUS CDECL wine_server_fd_to_handle(
    int fd,
    unsigned int access,
    unsigned int attributes,
    HANDLE *handle
);
enum server_fd_type
{
    FD_TYPE_INVALID,
    FD_TYPE_FILE,
    FD_TYPE_DIR,
    FD_TYPE_SOCKET,
    FD_TYPE_SERIAL,
    FD_TYPE_CHAR,
    FD_TYPE_DEVICE,
    FD_TYPE_NB_TYPES
};

extern int CDECL wine_server_handle_to_fd( HANDLE handle, unsigned int access, int *unix_fd, unsigned int *options );

static int debug_printf(char *format, ...) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(buffer, sizeof(buffer), format, args);
	if(n > 256) n = 256;
    va_end(args);
	DWORD r;
    write(2, buffer, n);
}

BOOL WINAPI SpawnUnixProcess(int *pUnixPid, const char * program, char * const*args) {
	int fd[3];
	int status;
	if ((status = wine_server_handle_to_fd(GetStdHandle(STD_INPUT_HANDLE), GENERIC_READ, fd+0, 0) != 0))
		fd[0] = -1;
	if ((status = wine_server_handle_to_fd(GetStdHandle(STD_OUTPUT_HANDLE), GENERIC_READ, fd+1, 0) != 0))
		fd[1] = -1;
	if ((status = wine_server_handle_to_fd(GetStdHandle(STD_ERROR_HANDLE), GENERIC_READ, fd+1, 0) != 0))
		fd[2] = -1;
	pid_t pid = fork();
	if(pid == 0) {
		if(fd[0] >= 0) dup2(fd[0], 0);
		if(fd[1] >= 0) dup2(fd[1], 1);
		if(fd[2] >= 0) dup2(fd[2], 2);
		execvp(program, args);
		_exit(127);
	} else if(pid == -1) {
		return FALSE;
	} else {
		*pUnixPid = pid;
		return TRUE;
	}
}

BOOL WINAPI GetExitStatusUnixProcess(int unixPid, int *exitStatus, BOOL doWait) {
	siginfo_t info;
	int r = waitid(P_PID, unixPid, &info, wait ? WEXITED : (WEXITED | WNOWAIT));
	if(r == 0) {
		*exitStatus = info.si_status;
		return TRUE;
	} else {
		return FALSE;
	}
}

BOOL WINAPI SpawnUnixProcessInPipe(
		LPSTR program,
		LPSTR *args,
		// stdin writer, stdout reader
		BOOL includeStderr,
		int *pUnixPid,
		HANDLE pPipeHandles[restrict 2]
		)
{
	// stdin reader, stdin writer, stdout reader, stdout writer
	int pipes[4];
	if(pipe(pipes) < 0) return FALSE;
	if(pipe(pipes+2) < 0) {
		close(pipes[0]);
		close(pipes[1]);
		return FALSE;
	}
	pid_t pid = fork();
	if(pid == 0) {
		close(pipes[1]);
		close(pipes[2]);
		dup2(pipes[0], 0);
		dup2(pipes[3], 1);
		if(includeStderr)
			dup2(pipes[3], 2);
		close(pipes[0]);
		close(pipes[3]);
		execvp(program, args);
		_exit(127);
	} else {
		close(pipes[0]);
		close(pipes[3]);
		if(pid != -1) {
			*pUnixPid = pid;
			if(wine_server_fd_to_handle(pipes[1], GENERIC_WRITE | SYNCHRONIZE, 0, pPipeHandles) != 0)
				pPipeHandles[0] = INVALID_HANDLE_VALUE;
			if(wine_server_fd_to_handle(pipes[2], GENERIC_READ | SYNCHRONIZE, 0, pPipeHandles+1) != 0)
				pPipeHandles[1] = INVALID_HANDLE_VALUE;
			close(pipes[1]);
			close(pipes[2]);
			return TRUE;
		} else {
			close(pipes[1]);
			close(pipes[2]);
			return FALSE;
		}
	}
}

BOOL WINAPI SpawnUnixProcessInPty(
		LPSTR program,
		LPSTR *args,
		HANDLE *pHandlePtyMaster,
		LPSTR *pPtyName,
		int *pUnixPid
		) {
    int ptyfd = posix_openpt(O_RDWR | O_NOCTTY);
	// TODO cleanup on error
    if (ptyfd == -1) return 0;
	if (grantpt(ptyfd) == -1 ||
			unlockpt(ptyfd) == -1 ||
			wine_server_fd_to_handle(ptyfd, GENERIC_READ | GENERIC_WRITE | SYNCHRONIZE, 0, pHandlePtyMaster) != 0)
	{
		close(ptyfd);
		return FALSE;
	}
	char *ptyname = ptsname(ptyfd);
	if(pPtyName) {
		*pPtyName = LocalAlloc(strlen(ptyname) + 1, 0);
		if(*pPtyName) strcpy(*pPtyName, ptyname);
	}
	pid_t pid = fork();
	if(pid == 0) {
		setsid();
		int tty = open(ptyname, O_RDWR);
		char *shell = getenv("SHELL");
		if(!shell) shell = "sh";
		if(tty < 0)
			_exit(126);
		putenv("TERM=dumb"); // no actual ansi support in wine
		unsetenv("COLORTERM");
		struct termios tb;
		tcgetattr(tty, &tb);
		tb.c_cc[VERASE] = '\b';
		tcsetattr(tty, TCSANOW, &tb);
		dup2(tty, 0);
		dup2(tty, 1);
		dup2(tty, 2);
		close(tty);
		// close random inherited wineserver fds every process inherits
		for(int i=3; i<20; i++)
			close(i);
		execvp(program, args);
		_exit(126);
	} else if(pid == -1) {
		CloseHandle(*pHandlePtyMaster);
		close(ptyfd);
		return FALSE;
	} else {
		if(pUnixPid) *pUnixPid = pid;
	}
	close(ptyfd);
	return TRUE;
}

NTSTATUS WINAPI ResizePty(HANDLE hPty, COORD *size) {
	int fd, needs_close, status;
	debug_printf("resizing? %d %d\n", size->X, size->Y);
	if ((status = wine_server_handle_to_fd(hPty, GENERIC_READ|GENERIC_WRITE, &fd, 0) != 0)) {
		debug_printf("resizing!? %d\n", status);
		return status;
	}
	debug_printf("resizing:fd %d\n");
	struct winsize ws;
	ws.ws_col = size->X;
	ws.ws_row = size->Y;
	// TODO get pixel size if possible
	ws.ws_xpixel = 0;
	ws.ws_ypixel = 0;
	int r = ioctl(fd, TIOCSWINSZ, &ws);
	debug_printf("resizing:ioctl() = %d\n", r);
	close(fd);
}
