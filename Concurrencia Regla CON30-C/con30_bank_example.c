//con30_bank_example.c - Ivan Alfredo Fernandez
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sched.h>   // <-- NECESARIO para sched_yield()

static long long saldo_cuenta = 0;
static pthread_mutex_t mutex_cuenta = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    long iterations;
    long long retiro;
    int use_lock; //0 = NO conforme, 1 = conforme
} thread_args_t;

static void* retirar_dinero(void* arg) {
    thread_args_t* a = (thread_args_t*)arg;

    for (long i = 0; i < a->iterations; i++) {

        if (a->use_lock) {
            //CONFORME: sección crítica protegida
            pthread_mutex_lock(&mutex_cuenta);
            if (saldo_cuenta >= a->retiro) {
		sched_yield(); //Se incluye para igualar las condiciones de planificación con --bad; el mutex mantiene la exclusión mutua
                saldo_cuenta -= a->retiro;
            }
            pthread_mutex_unlock(&mutex_cuenta);

        } else {
            //NO CONFORME: check-then-act sin sincronización
            if (saldo_cuenta >= a->retiro) {
                sched_yield(); //Amplifica la ventana de carrera para hacer visible la race condition
                saldo_cuenta -= a->retiro;
            }
        }
    }

    return NULL;
}

static void usage(const char* prog) {
    fprintf(stderr,
        "Uso:\n"
        "  %s --bad  [hilos] [retiro] [saldo_inicial] [iteraciones]\n"
        "  %s --good [hilos] [retiro] [saldo_inicial] [iteraciones]\n\n"
        "Ejemplo recomendado:\n"
        "  %s --bad  2 800 1000 1\n"
        "  %s --good 2 800 1000 1\n",
        prog, prog, prog, prog);
}

int main(int argc, char** argv) {

    if (argc < 2) {
        usage(argv[0]);
        return 1;
    }

    int use_lock = 0;
    if (strcmp(argv[1], "--good") == 0) use_lock = 1;
    else if (strcmp(argv[1], "--bad") == 0) use_lock = 0;
    else {
        usage(argv[0]);
        return 1;
    }

    int nthreads = (argc >= 3) ? atoi(argv[2]) : 2;
    long long retiro = (argc >= 4) ? atoll(argv[3]) : 800;
    long long saldo_inicial = (argc >= 5) ? atoll(argv[4]) : 1000;
    long iterations = (argc >= 6) ? atol(argv[5]) : 1;

    if (nthreads <= 0 || retiro <= 0 || iterations <= 0) {
        fprintf(stderr, "Parámetros inválidos.\n");
        return 1;
    }

    pthread_t* threads = calloc(nthreads, sizeof(pthread_t));
    if (!threads) {
        perror("calloc");
        return 1;
    }

    saldo_cuenta = saldo_inicial;

    thread_args_t args;
    args.iterations = iterations;
    args.retiro = retiro;
    args.use_lock = use_lock;

    for (int i = 0; i < nthreads; i++) {
        pthread_create(&threads[i], NULL, retirar_dinero, &args);
    }

    for (int i = 0; i < nthreads; i++) {
        pthread_join(threads[i], NULL);
    }

    long long esperado = saldo_inicial - retiro;
    if (esperado < 0) esperado = 0;

    printf("Modo: %s\n", use_lock ? "CONFORME (--good, con mutex)"
                                 : "NO CONFORME (--bad, sin mutex)");
    printf("Hilos: %d | Retiro: %lld | Saldo inicial: %lld\n",
           nthreads, retiro, saldo_inicial);
    printf("Saldo final: %lld\n", saldo_cuenta);
    printf("Esperado (con sincronización): %lld\n", esperado);

    pthread_mutex_destroy(&mutex_cuenta);
    free(threads);
    return 0;
}
