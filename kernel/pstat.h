// Informacion de planificacion (MLFQ) de un proceso, tal como la devuelve
// la llamada al sistema getpinfo(). Se comparte entre kernel y usuario.
struct pinfo {
  int pid;
  int state;     // enum procstate: 0=UNUSED 1=USED 2=SLEEPING 3=RUNNABLE
                 //                 4=RUNNING 5=ZOMBIE
  int queue;     // cola actual: 0, 1 o 2
  int ticks[3];  // ticks de CPU consumidos en Q0, Q1 y Q2
  uint ctime;    // tick en que se creo el proceso
  uint etime;    // tick en que termino (0 si aun no termina)
  uint rtime;    // ticks totales de CPU
  char name[16];
};
