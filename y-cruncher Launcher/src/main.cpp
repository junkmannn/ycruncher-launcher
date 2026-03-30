#include <string> // std::string, std::to_string()
#include <istream> // std::ws
#include <sstream> // std::istringstream
#include <cstdio> // std::FILE, std::fprintf(), stdout, stderr
#include <cstddef> // NULL
#include <cstdlib> // EXIT_SUCCESS, EXIT_FAILURE
#include <cstring> // std::strcmp()
#include <ctime> // std::time_t, std::time(), std::difftime()
#include <Windows.h>
#include <conio.h> // _getch()

#define PRINT_WIN32_ERR(FUN) \
	std::fprintf(stderr, #FUN " failed with error code %lu\n", GetLastError())

HANDLE create_job();
HANDLE create_process_in_job(HANDLE hJob, LPCTSTR lpApplicationName, LPTSTR lpCommandLine);
int parse_args(int argc, char** argv, int& mem_usage, int& time_limit);
void set_launched_from_explorer();
void print_usage(std::FILE* stream);
void any_key();
bool str_to_int(const std::string& s, int& x);

bool launched_from_explorer;

int main(int argc, char** argv) {
	set_launched_from_explorer();

	int mem_usage;
	int time_limit;

	switch (parse_args(argc, argv, mem_usage, time_limit)) {
	case 1:
		any_key();
		return EXIT_SUCCESS;
	case -1:
		any_key();
		return EXIT_FAILURE;
	}

	HANDLE job_hdle = create_job();
	if (!job_hdle) {
		any_key();
		return EXIT_FAILURE;
	}

	std::string args = " stress -M:";
	args += std::to_string(mem_usage) += "M -D:120";
	HANDLE proc_hdle = create_process_in_job(job_hdle, "y-cruncher.exe", args.data());
	if (!proc_hdle) {
		CloseHandle(job_hdle);
		any_key();
		return EXIT_FAILURE;
	}

	std::time_t time_beg = std::time(NULL);
	while (true) {
		switch (WaitForSingleObject(proc_hdle, 1000)) {
		case WAIT_FAILED:
			PRINT_WIN32_ERR(WaitForSingleObject);
		case WAIT_OBJECT_0:
			goto stop_waiting;
		case WAIT_TIMEOUT:
			if (std::difftime(std::time(NULL), time_beg) >= time_limit) {
				goto stop_waiting;
			}
		}
	}
stop_waiting:

	CloseHandle(proc_hdle);
	CloseHandle(job_hdle);

	any_key();
	return EXIT_SUCCESS;
}

HANDLE create_job() {
	HANDLE hdle = CreateJobObjectA(NULL, NULL);
	if (!hdle) {
		PRINT_WIN32_ERR(CreateJobObjectA);
		return NULL;
	}
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {0};
	info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	BOOL ok = SetInformationJobObject(hdle,
		JobObjectExtendedLimitInformation, &info, sizeof(info));
	if (!ok) {
		PRINT_WIN32_ERR(SetInformationJobObject);
		CloseHandle(hdle);
		return NULL;
	}
	return hdle;
}

HANDLE create_process_in_job(HANDLE hJob, LPCTSTR lpApplicationName, LPTSTR lpCommandLine) {
	STARTUPINFO si = {0};
	si.cb = sizeof(si);
	PROCESS_INFORMATION pi = {0};
	BOOL ok = CreateProcessA(lpApplicationName, lpCommandLine, NULL,
		NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &si, &pi);
	if (!ok) {
		PRINT_WIN32_ERR(CreateProcessA);
		return NULL;
	}
	if (!AssignProcessToJobObject(hJob, pi.hProcess)) {
		PRINT_WIN32_ERR(AssignProcessToJobObject);
		TerminateProcess(pi.hProcess, 0);
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		return NULL;
	}
	if (ResumeThread(pi.hThread) == (DWORD)-1) {
		PRINT_WIN32_ERR(ResumeThread);
		TerminateProcess(pi.hProcess, 0);
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		return NULL;
	}
	return pi.hProcess;
}

void set_launched_from_explorer() {
	DWORD tmp;
	launched_from_explorer = GetConsoleProcessList(&tmp, 1) == 1;
}

int parse_args(int argc, char** argv, int& mem_usage, int& time_limit) {
	if (argc == 2) {
		if (std::strcmp("-h", argv[1]) == 0 || std::strcmp("--help", argv[1]) == 0) {
			print_usage(stdout);
			return 1;
		}
	} else if (argc == 3) {
		if (str_to_int(argv[1], mem_usage) && mem_usage > 0
			&& str_to_int(argv[2], time_limit) && time_limit > 0) {
			return 0;
		}
	}
	print_usage(stderr);
	return -1;
}

void print_usage(std::FILE* stream) {
	std::fprintf(stream,
		"Usage:\n"
		"\tprogram-name <mem-usage> <time-limit>\n"
		"\tprogram-name --help\n"
		"Parameters:\n"
		"\t<mem-usage>     How much memory to use, in megabytes.\n"
		"\t<time-limit>    How long to run the test, in seconds.\n"
		"Options:\n"
		"\t-h, --help      Display this help message.\n");
}

void any_key() {
	if (launched_from_explorer) {
		std::fprintf(stdout, "Press any key to continue . . .\n");
		_getch();
	}
}

bool str_to_int(const std::string& s, int& x) {
	std::istringstream iss(s);
	iss >> x >> std::ws;
	return iss && iss.eof();
}
