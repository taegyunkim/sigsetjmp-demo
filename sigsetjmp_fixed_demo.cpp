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

bool safe_null_deref_fixed(const char* test_name) {
    std::cout << "\n=== " << test_name << " ===" << std::endl;
    
    // Arm the signal handler
    t_jmpenv_armed = 1;
    
    // Set up the jump point with savesigs=1 (THE FIX!)
    if (sigsetjmp(t_jmpenv, 1) != 0) {  // savesigs=1 means signal mask IS restored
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

void demonstrate_fixed_version() {
    std::cout << "Demonstrating FIXED version with savesigs=1\n" << std::endl;
    
    setup_signal_handler();
    
    // First null pointer dereference - should be caught and recovered
    std::cout << "Attempting first null pointer dereference (should recover):" << std::endl;
    bool success1 = safe_null_deref_fixed("First Attempt");
    std::cout << "First attempt result: " << (success1 ? "SUCCESS" : "RECOVERED") << std::endl;
    
    std::cout << "\nWaiting a moment..." << std::endl;
    sleep(1);
    
    // Second null pointer dereference - should also work with savesigs=1
    std::cout << "\nAttempting second null pointer dereference (should also recover):" << std::endl;
    bool success2 = safe_null_deref_fixed("Second Attempt");
    std::cout << "Second attempt result: " << (success2 ? "SUCCESS" : "RECOVERED") << std::endl;
    
    std::cout << "\nBoth attempts recovered successfully!" << std::endl;
    std::cout << "Signal mask was properly restored each time." << std::endl;
}

int main() {
    std::cout << "Program starting with PID: " << getpid() << std::endl;
    
    demonstrate_fixed_version();
    
    std::cout << "\nProgram completed successfully!" << std::endl;
    return 0;
}