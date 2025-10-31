#include <iostream>
#include <csignal>
#include <csetjmp>
#include <unistd.h>
#include <cstring>

// Thread-local variables for signal handling
thread_local sigjmp_buf t_jmpenv;
thread_local volatile sig_atomic_t t_jmpenv_armed = 0;
thread_local int fault_count = 0;

static void segv_handler(int signo, siginfo_t* info, void* context) {
    std::cout << "SIGSEGV handler called! Fault #" << (fault_count + 1) << std::endl;
    std::cout << "Signal armed: " << (t_jmpenv_armed ? "YES" : "NO") << std::endl;

    if (!t_jmpenv_armed) {
        std::cout << "Not armed - would restore default handler and re-raise" << std::endl;
        // In real code, this would restore the old handler and re-raise
        // For demo purposes, we'll just exit
        exit(1);
    }

    fault_count++;
    std::cout << "Jumping back to safe location..." << std::endl;

    // Jump back to the sigsetjmp location
    siglongjmp(t_jmpenv, 1);
}

void setup_signal_handler() {
    struct sigaction sa;
    sa.sa_sigaction = segv_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_SIGINFO;

    if (sigaction(SIGSEGV, &sa, nullptr) != 0) {
        perror("sigaction failed");
        exit(1);
    }

    std::cout << "Signal handler installed" << std::endl;
}

bool safe_null_deref(const char* test_name) {
    std::cout << "\n=== " << test_name << " ===" << std::endl;

    // Arm the signal handler
    t_jmpenv_armed = 1;

    // Set up the jump point with savesigs=0 (THE PROBLEM!)
    if (sigsetjmp(t_jmpenv, 0) != 0) {  // savesigs=0 means signal mask NOT restored
        std::cout << "Recovered from segfault!" << std::endl;
        t_jmpenv_armed = 0;
        return false;  // Fault occurred
    }

    std::cout << "About to dereference null pointer..." << std::endl;

    // This will cause SIGSEGV
    char* null_ptr = nullptr;
    *null_ptr = 'X';  // BOOM!

    // Should never reach here
    std::cout << "ERROR: This should not print!" << std::endl;
    t_jmpenv_armed = 0;
    return true;
}

void demonstrate_signal_mask_bug() {
    std::cout << "Demonstrating signal mask bug with savesigs=0\n" << std::endl;

    setup_signal_handler();

    // First null pointer dereference - should be caught and recovered
    std::cout << "Attempting first null pointer dereference (should recover):" << std::endl;
    bool success1 = safe_null_deref("First Attempt");
    std::cout << "First attempt result: " << (success1 ? "SUCCESS" : "RECOVERED") << std::endl;

    std::cout << "\nWaiting a moment..." << std::endl;
    sleep(1);

    // Second null pointer dereference - THIS IS THE BUG!
    // SIGSEGV is now blocked from the first recovery, so this won't trigger the handler
    std::cout << "\nAttempting second null pointer dereference (should recover, but won't!):" << std::endl;
    bool success2 = safe_null_deref("Second Attempt");
    std::cout << "Second attempt result: " << (success2 ? "SUCCESS" : "RECOVERED") << std::endl;

    // If we get here, the signal was blocked and the crash was ignored!
    std::cout << "\nDANGER: Program continued after second null deref!" << std::endl;
    std::cout << "This means SIGSEGV is blocked - future crashes will be silent!" << std::endl;

    // Let's try a third time to really prove the point
    std::cout << "\nTrying third null dereference (definitely won't work):" << std::endl;
    char* null_ptr = nullptr;
    *null_ptr = 'Z';  // This should crash but won't!

    std::cout << "CRITICAL BUG: Even direct null deref didn't crash!" << std::endl;
    std::cout << "Program is now in a dangerous state with blocked SIGSEGV" << std::endl;
}

int main() {
    std::cout << "Program starting with PID: " << getpid() << std::endl;

    demonstrate_signal_mask_bug();

    std::cout << "\nProgram completed - this should not happen!" << std::endl;
    return 0;
}
