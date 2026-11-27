extern "C" {
#include "axiovar_rt.h"
}

#include <cassert>
#include <cstdint>
#include <iostream>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

int run_expect_exit_101(void (*fn)()) {
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        // Silenciar stderr en subproceso esperado para mantener limpio el log de pruebas
        freopen("/dev/null", "w", stderr);
        fn();
        _exit(0);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    assert(WIFEXITED(status));
    return WEXITSTATUS(status);
}

void trigger_bounds_oob() {
    axv_bounds_check(5, 5);
}

void trigger_vec_oob() {
    axv_vec v = axv_vec_new(sizeof(int32_t));
    int32_t x = 10;
    axv_vec_push(&v, &x);
    (void)axv_vec_get_ptr(&v, 2);
}

struct MutexWorkerArg {
    axv_mutex* m;
};

void* mutex_worker(void* raw) {
    auto* arg = static_cast<MutexWorkerArg*>(raw);
    for (int i = 0; i < 1000; ++i) {
        axv_mutex_lock(arg->m);
        int32_t* val = static_cast<int32_t*>(axv_mutex_data(arg->m));
        *val += 1;
        axv_mutex_unlock(arg->m);
    }
    return nullptr;
}

void* chan_sender(void* raw) {
    auto* ch = static_cast<axv_channel*>(raw);
    for (int32_t i = 1; i <= 5; ++i) {
        axv_channel_send(ch, &i);
    }
    return nullptr;
}

} // namespace

int main() {
    // 1. alloc / free
    int32_t* arr = static_cast<int32_t*>(axv_alloc(sizeof(int32_t), 4));
    assert(arr != nullptr);
    assert(arr[0] == 0 && arr[3] == 0);
    arr[2] = 99;
    assert(arr[2] == 99);
    axv_free(arr);

    // 2. Bounds check OK & Exit 101 Panic
    assert(axv_bounds_check(0, 3) == 0);
    assert(axv_bounds_check(2, 3) == 2);
    assert(run_expect_exit_101(trigger_bounds_oob) == 101);
    assert(run_expect_exit_101(trigger_vec_oob) == 101);

    // 3. UTF-8 strings: "a🚀é" -> 3 codepoints, 7 bytes
    axv_str s = axv_str_from_cstr("a\xF0\x9F\x9A\x80\xC3\xA9");
    assert(axv_str_byte_len(s) == 7);
    assert(axv_str_char_len(s) == 3);
    assert(axv_str_char_at(s, 0) == 'a');
    assert(axv_str_char_at(s, 1) == 0x1F680);
    assert(axv_str_char_at(s, 2) == 0xE9);

    axv_str csv = axv_str_from_cstr("uno,dos,tres");
    axv_str sep = axv_str_from_cstr(",");
    axv_vec parts = axv_str_split(csv, sep);
    assert(axv_vec_len(&parts) == 3);
    axv_str rejoined = axv_str_join(&parts, axv_str_from_cstr("-"));
    assert(axv_str_eq(rejoined, axv_str_from_cstr("uno-dos-tres")));
    axv_str_free(rejoined);
    axv_vec_free(&parts);

    // 4. Vec dynamic growth
    axv_vec v = axv_vec_new(sizeof(int32_t));
    for (int32_t i = 0; i < 32; ++i) axv_vec_push(&v, &i);
    assert(axv_vec_len(&v) == 32);
    assert(*static_cast<int32_t*>(axv_vec_get_ptr(&v, 31)) == 31);
    int32_t popped = 0;
    axv_vec_pop(&v, &popped);
    assert(popped == 31 && axv_vec_len(&v) == 31);
    axv_vec_free(&v);

    // 5. Mutex pthreads contention
    int32_t init_v = 0;
    axv_mutex* mtx = axv_mutex_new(sizeof(int32_t), &init_v);
    axv_task* tasks[4];
    MutexWorkerArg w_arg{mtx};
    for (int i = 0; i < 4; ++i) tasks[i] = axv_task_spawn(mutex_worker, &w_arg);
    for (int i = 0; i < 4; ++i) axv_task_join(tasks[i]);
    axv_mutex_lock(mtx);
    assert(*static_cast<int32_t*>(axv_mutex_data(mtx)) == 4000);
    axv_mutex_unlock(mtx);
    axv_mutex_free(mtx);

    // 6. Channel pthreads producer/consumer
    axv_channel* ch = axv_channel_new(sizeof(int32_t));
    axv_task* st = axv_task_spawn(chan_sender, ch);
    int sum = 0;
    for (int i = 0; i < 5; ++i) {
        int32_t out = 0;
        axv_channel_recv(ch, &out);
        sum += out;
    }
    axv_task_join(st);
    assert(sum == 15);
    axv_channel_free(ch);

    std::cout << "[PASS] runtime tests (incl. exit 101 panic & pthreads)\n";
    return 0;
}
