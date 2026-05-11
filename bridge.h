extern NTSYSAPI NTSTATUS CDECL wine_server_fd_to_handle(int fd, unsigned int access, unsigned int attributes, HANDLE *handle);
extern int CDECL wine_server_handle_to_fd( HANDLE handle, unsigned int access, int *unix_fd, unsigned int *options );

extern BOOL WINAPI SpawnUnixProcess(int *pUnixPid, const char * program, char * const * args);
extern BOOL WINAPI GetExitStatusUnixProcess(int unixPid, int *exitStatus, BOOL doWait);
extern BOOL WINAPI SpawnUnixProcessInPty(LPSTR program, LPSTR *args, HANDLE *pHandlePtyMaster, LPSTR *pPtyName, int *pUnixPid);
extern NTSTATUS WINAPI ResizePty(HANDLE hPty, COORD *size);
BOOL WINAPI SpawnUnixProcessInPipe(LPSTR program, LPSTR *args, BOOL includeStderr, int *pUnixPid, HANDLE pPipeHandles[restrict 2]);
