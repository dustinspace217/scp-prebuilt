// Calls the real SCP_DumpStack at one point of the symbol setup's life; argv[1] picks it. 0 = returned, prints the frame count.
#include <windows.h>
#include <dbghelp.h>
#include "globalincs/mspdb_callstack.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <thread>
struct Handler : SCP_IDumpHandler {
	int frames = 0;
	bool ResolveSymbols() { return true; }
	void OnBegin() {}
	void OnEntry(void*, const char*, const char*) { frames++; }
	void OnError(const char* e) { printf("error %s\n", e); }
	void OnEnd() {}
};
// an error inside the stack walk asks for a stack trace too, on the walker's own thread
struct NestedHandler : Handler {
	HRESULT nested = S_FALSE;
	void OnEntry(void*, const char*, const char*) { if (frames++ == 0) { Handler inner; nested = SCP_DumpStack(&inner); } }
};
int main(int, char** argv) {
	setvbuf(stdout, nullptr, _IONBF, 0);
	if (!strcmp(argv[1], "failed")) {
		// a process may only call SymInitialize once, so FSO's own call fails
		SymInitialize(GetCurrentProcess(), nullptr, FALSE);
		SCP_mspdbcs_Initialise();
	} else if (strcmp(argv[1], "before")) {
		SCP_mspdbcs_Initialise();
	}
	if (!strcmp(argv[1], "after"))
		SCP_mspdbcs_Cleanup();
	if (!strcmp(argv[1], "threads")) {
		DWORD before = 0, after = 0;
		GetProcessHandleCount(GetCurrentProcess(), &before);
		std::atomic<int> empty{0}, failed{0};
		auto work = [&]() { for (int i = 0; i < 100; i++) { Handler t; if (FAILED(SCP_DumpStack(&t))) failed++; else if (t.frames == 0) empty++; } };
		std::thread a(work), b(work);
		a.join(); b.join();
		GetProcessHandleCount(GetCurrentProcess(), &after);
		printf("200 dumps on two threads: failed %d, without frames %d, handles %+d\n", failed.load(), empty.load(), (int)(after - before));
		return 0;
	}
	if (!strcmp(argv[1], "nested")) {
		for (int i = 0; i < 3; i++) {
			NestedHandler n;
			const HRESULT outer = SCP_DumpStack(&n);
			printf("outer 0x%08lx with %d frames, nested 0x%08lx; ", (unsigned long)outer, n.frames, (unsigned long)n.nested);
		}
		printf("\n");
		return 0;
	}
	Handler h;
	const HRESULT r = SCP_DumpStack(&h);
	printf("returned 0x%08lx with %d frames\n", (unsigned long)r, h.frames);
	if (!strcmp(argv[1], "failed")) { SCP_mspdbcs_Cleanup(); printf("cleanup returned\n"); }
	return 0;
}
