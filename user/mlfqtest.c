// mlfqtest: prueba del planificador MLFQ (Trabajo de Unidad II).
//
// Uso:  mlfqtest [N]
//   N = ticks de CPU del hijo 1 (CPU-bound largo). Por defecto 15.
//
// Crea 3 hijos con fork():
//   Hijo 1: CPU-bound largo   (calculo matematico hasta consumir N ticks)
//   Hijo 2: CPU-bound corto   (calculo matematico hasta consumir 2 ticks)
//   Hijo 3: interactivo/E-S   (calculo muy breve + pause(2), repetido)
// y al terminar imprime ticks[0], ticks[1], ticks[2] de cada hijo
// (obtenidos con getpinfo) junto con la salida esperada por la teoria.
//
// La carga de CPU se mide en ticks que el kernel cobra al proceso (rtime),
// no en iteraciones del bucle, asi el resultado no depende de la velocidad
// de la maquina ni de QEMU.

#include "kernel/types.h"
#include "kernel/pstat.h"
#include "user/user.h"

#define ZOMBIE 5 // enum procstate del kernel

// Calculo matematico entero (congruencial lineal de 64 bits) hasta que
// el kernel haya cobrado `target` ticks de CPU a este proceso.
static void
burn(int target)
{
  struct pinfo pi;
  volatile uint64 acc = 12345;
  int i;

  for (;;) {
    for (i = 0; i < 20000; i++)
      acc = acc * 6364136223846793005UL + 1442695040888963407UL;
    getpinfo(0, &pi);
    if (pi.rtime >= (uint)target)
      break;
  }
}

// Calculo muy breve (no llega a consumir un tick de reloj).
static void
brief(void)
{
  volatile uint64 acc = 1;
  int i;

  for (i = 0; i < 1000; i++)
    acc = acc * 6364136223846793005UL + 1442695040888963407UL;
}

static void
child(int which, int n)
{
  int i;

  if (which == 1) {
    burn(n); // CPU-bound largo
  } else if (which == 2) {
    burn(2); // CPU-bound corto
  } else {
    // Interactivo: calculo breve y a dormir 2 ticks, repetidamente.
    for (i = 0; i < n / 2 + 1; i++) {
      brief();
      pause(2);
    }
  }
  exit(0);
}

static char *names[] = {"", "Hijo 1 (CPU-bound largo) ", "Hijo 2 (CPU-bound corto) ",
                        "Hijo 3 (interactivo / E-S)"};

int
main(int argc, char *argv[])
{
  int n = 15, i, pid[4];
  struct pinfo pi[4];
  int ok = 1;

  if (argc > 1)
    n = atoi(argv[1]);
  if (n < 4)
    n = 4;

  // Si la prueba es corta, esperar a que pase el proximo priority boost
  // (cada 100 ticks) para que ninguno ocurra mientras corre y el
  // resultado sea exacto.
  if (n + 10 < 100) {
    int waited = 0;
    while (uptime() % 100 + n + 10 > 100) {
      if (!waited)
        printf("mlfqtest: esperando una ventana sin priority boost...\n");
      waited = 1;
      pause(1);
    }
  }

  printf("mlfqtest: inicio en tick %d (hijo 1 = %d ticks de CPU)\n", uptime(), n);

  for (i = 1; i <= 3; i++) {
    pid[i] = fork();
    if (pid[i] < 0) {
      printf("mlfqtest: fork fallo\n");
      exit(1);
    }
    if (pid[i] == 0)
      child(i, n);
  }

  // Esperar a que los 3 hijos sean ZOMBIE (ya terminaron pero todavia no
  // se reciclaron con wait()): asi sus metricas estan completas, etime
  // incluido.
  for (;;) {
    int done = 0;
    for (i = 1; i <= 3; i++) {
      if (getpinfo(pid[i], &pi[i]) == 0 && pi[i].state == ZOMBIE)
        done++;
    }
    if (done == 3)
      break;
    pause(1);
  }

  printf("\n=== Resultado MLFQ ===\n");
  for (i = 1; i <= 3; i++) {
    printf("%s pid=%d\n", names[i], pi[i].pid);
    printf("    ticks[0]=%d ticks[1]=%d ticks[2]=%d | cola final=%d\n",
           pi[i].ticks[0], pi[i].ticks[1], pi[i].ticks[2], pi[i].queue);
    printf("    ctime=%d etime=%d rtime=%d\n", pi[i].ctime, pi[i].etime,
           pi[i].rtime);
  }

  // Verificacion contra la teoria (solo valida sin priority boost).
  if (n + 10 < 100) {
    int ok1 = pi[1].ticks[0] == 1 && pi[1].ticks[1] == 2 &&
              pi[1].ticks[2] == n - 3;
    int ok2 = pi[2].ticks[0] == 1 && pi[2].ticks[1] == 1 &&
              pi[2].ticks[2] == 0;
    int ok3 = pi[3].ticks[1] == 0 && pi[3].ticks[2] == 0 &&
              pi[3].queue == 0;
    printf("\nEsperado Hijo 1: ticks[0]=1 ticks[1]=2 ticks[2]=%d -> %s\n", n - 3,
           ok1 ? "OK" : "FALLO");
    printf("Esperado Hijo 2: ticks[0]=1 ticks[1]=1 ticks[2]=0  -> %s\n",
           ok2 ? "OK" : "FALLO");
    printf("Esperado Hijo 3: siempre en Q0 (ticks[1]=0 ticks[2]=0) -> %s\n",
           ok3 ? "OK" : "FALLO");
    ok = ok1 && ok2 && ok3;
    printf("RESULTADO FINAL: %s\n", ok ? "TODO CORRECTO" : "HAY DIFERENCIAS");
  } else {
    printf("\n(ejecucion larga: hubo priority boost, no se verifica el "
           "resultado exacto)\n");
  }

  for (i = 1; i <= 3; i++)
    wait(0);
  exit(ok ? 0 : 1);
}
