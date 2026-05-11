MINGCC=x86_64-w64-mingw32-gcc
WINECC=winegcc
WINECFLAGS=-I../wine/build64/include -I../wine/include

# lxrun.exe: main.o input.o

all: bridge.dll.so bridge.dll lxrun.exe

bridge.def: bridge.spec
	winebuild --def -E bridge.spec -o bridge.def

libbridge.a: bridge.def
	x86_64-w64-mingw32-dlltool -d bridge.def -l libbridge.a

lxrun-winelib.exe.so lxrun-winelib.exe: main.c input.c bridge.c
	winegcc -o lxrun-winelib.exe main.c input.c bridge.c

lxrun.exe: main.c input.c libbridge.a
	$(MINGCC) -o lxrun.exe main.c input.c -L. -lbridge

unixpipe.exe: unixpipe.c libbridge.a
	$(MINGCC) -o $@ unixpipe.c -L. -lbridge

cat.exe: cat.c
	$(MINGCC) -o $@ -municode cat.c

utftest.exe: utftest.c
	$(MINGCC) -o utftest.exe utftest.c

bridge.dll.so: bridge.c bridge.spec
	winegcc -shared -fPIC -o bridge.dll bridge.c bridge.spec -lntdll

bridge.dll: bridge.spec
	winebuild --fake-module --dll -E bridge.spec -o bridge.dll

hello-winelib.exe: hello.c
	$(WINECC) $(WINECFLAGS) -o hello-winelib.exe hello.c

hello-windows.exe: hello.c
	$(MINGCC) -o hello-windows.exe hello.c

clean:
	rm *.exe *.dll *.so *.a
