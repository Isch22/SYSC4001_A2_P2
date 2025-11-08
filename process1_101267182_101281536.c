/* 
Assignment 2 Part 2 Process 1

Author: Ishan Chandra 101267182
Author: Wyatt West 101281536

*/

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <errno.h>

//Shared memory layout for Part4
struct shared_data {
    int multiple;     
    int p1_counter;   
    int done;        
};

//semun for semctl Part5
union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
    struct seminfo *__buf;
};

//Semaphore helpers Part5
static int semid = -1;

static void sem_P(void) {                 
    struct sembuf op = {0, -1, 0};
    if (semop(semid, &op, 1) == -1) {
        perror("semop P");
        exit(1);
    }
}

static void sem_V(void) {                 
    struct sembuf op = {0, +1, 0};
    if (semop(semid, &op, 1) == -1) {
        perror("semop V");
        exit(1);
    }
}

int main(int argc, char *argv[])
{
    //Choose multiple Part4
    int multiple = (argc > 1) ? atoi(argv[1]) : 3;
    if (multiple == 0) multiple = 3;

    //Create keys for SHM + semaphore Parts4 and 5
    key_t shm_key = ftok(".", 0x42);
    if (shm_key == -1) { perror("ftok shm"); return 1; }

    key_t sem_key = ftok(".", 0x43);
    if (sem_key == -1) { perror("ftok sem"); return 1; }

    //Allocate shared memory Part4
    int shmid = shmget(shm_key, sizeof(struct shared_data), IPC_CREAT | 0666);
    if (shmid == -1) { perror("shmget"); return 1; }

    struct shared_data *shm =
        (struct shared_data*)shmat(shmid, NULL, 0);
    if (shm == (void*)-1) { perror("shmat"); return 1; }

    //Create + init semaphore Part5
    semid = semget(sem_key, 1, IPC_CREAT | 0666);
    if (semid == -1) { perror("semget"); return 1; }

    union semun arg;
    arg.val = 1; 
    if (semctl(semid, 0, SETVAL, arg) == -1) {
        perror("semctl SETVAL");
        return 1;
    }

    //Initialize shared data Part4, protected by semaphore Part5
    sem_P();
    shm->multiple   = multiple;
    shm->p1_counter = 0;
    shm->done       = 0;
    sem_V();

    //Part1 + Part2: fork + exec to create Process 2
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        execl("./proc2", "proc2", (char*)NULL);
        perror("execl ./proc2");       
        _exit(127);
    }

    printf("P1 (PID=%d) started. P2 (PID=%d) will run ./proc2\n", getpid(), pid);
    printf("Shared multiple=%d. P2 starts reacting after p1_counter > 100.\n", multiple);

    // Combined behavior Parts1–5
    int cycle = 0;
    while(1) {
        // Part3
        int status;
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            printf("P1: detected P2 exit (status=%d). Marking done and exiting.\n", status);
            sem_P();
            shm->done = 1;
            sem_V();
            break;
        }

        // Part4 + 5
        sem_P();
        if (shm->done) {
            sem_V();
            break;
        }

        shm->p1_counter++;
        int c = shm->p1_counter;
        int m = shm->multiple;

        // Part4
        if (c > 500) {
            shm->done = 1;
            sem_V();
            printf("P1 cycle %d: p1_counter=%d > 500, finishing.\n", cycle, c);
            break;
        }

        sem_V();

        // Part2
        if (c % m == 0) {
            printf("P1 cycle %d: p1_counter=%d — %d is a multiple of %d\n",
                   cycle, c, c, m);
        } else {
            printf("P1 cycle %d: p1_counter=%d\n", cycle, c);
        }

        cycle++;
        sleep(1);
    }

    // Part3
    int status;
    waitpid(pid, &status, 0);

    // Part4
    if (shmdt(shm) == -1) perror("shmdt");
    if (shmctl(shmid, IPC_RMID, NULL) == -1) perror("shmctl IPC_RMID");

    // Part5
    if (semctl(semid, 0, IPC_RMID) == -1) perror("semctl IPC_RMID");

    printf("P1: cleanup complete. Exiting.\n");
    return 0;
}
