/* 
Assignment 2 Part 2 Process 2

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

//match struct in proc1.c Part4
struct shared_data {
    int multiple;
    int p1_counter;
    int done;
};

union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
    struct seminfo *__buf;
};

//semaphore helpers Part5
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

int main(void)
{
    //attach to shared memory Part4
    key_t shm_key = ftok(".", 0x42);
    if (shm_key == -1) { perror("ftok shm"); return 1; }

    key_t sem_key = ftok(".", 0x43);
    if (sem_key == -1) { perror("ftok sem"); return 1; }

    int shmid = shmget(shm_key, sizeof(struct shared_data), 0666);
    if (shmid == -1) { perror("shmget"); return 1; }

    struct shared_data *shm =
        (struct shared_data*)shmat(shmid, NULL, 0);
    if (shm == (void*)-1) { perror("shmat"); return 1; }

    //attach to semaphore Part5
    semid = semget(sem_key, 1, 0666);
    if (semid == -1) { perror("semget"); return 1; }

    //Part2 process is started by exec() from P1.
    printf("P2 (PID=%d) started via exec(). Waiting for p1_counter > 100...\n",
           getpid());

    //wait for p1_counter > 100 Part4
    while(1) {
        sem_P();
        int pc   = shm->p1_counter;
        int done = shm->done;
        sem_V();

        if (done) {
            printf("P2: detected done while waiting (p1_counter=%d). Exiting.\n", pc);
            shmdt(shm);
            return 0;
        }
        if (pc > 100) break;
        usleep(100000);
    }

    //main loop decrement local counter, read shared data Parts2,4,5
    int local = 0;
    int cycle = 0;

    while(1) {
        // Protected read Part5 of shared data Part4
        sem_P();
        int m      = shm->multiple;
        int pc     = shm->p1_counter;
        int done   = shm->done;
        sem_V();

        //termination from Part4:
        if (done || pc > 500) {
            printf("P2: finishing (done=%d, p1_counter=%d) at cycle %d.\n",
                   done, pc, cycle);
            break;
        }

        // Part2
        if (m != 0 && (local % m) == 0) {
            printf("P2 cycle %d: p1_counter=%d, local=%d — %d is a multiple of %d\n",
                   cycle, pc, local, local, m);
        } else {
            printf("P2 cycle %d: p1_counter=%d, local=%d\n",
                   cycle, pc, local);
        }

        // Part2 decrement local counter each loop
        local--;
        cycle++;
        sleep(1);
    }

    // Part3/4/5 clean detach; P1 will waitpid() and cleanup IPC
    if (shmdt(shm) == -1) perror("shmdt");

    return 0;
}
