#pragma once
#include <pthread.h>
#include "util.h"

#define NUM_THREADS 4

// Stores a possible schedule in the order its tasks should be completed.
// Each element of taskOrder is an index into the tasks array.
typedef struct schedule
{
    int taskCount;
    int taskOrder[MAX_TASKS];
    double totalTime;
} schedule_t;

// Each memo entry remembers the best remaining schedule for a set of completed tasks.
typedef struct memoEntry
{
    int completedTasks[MAX_TASKS];
    schedule_t currSched;
    struct memoEntry *next;
} memoEntry_t;

typedef struct threadArgs
{
    task_t *tasks; // gives the thread access to the tasks
    int start;
    int end;
    schedule_t idealSched;
} threadArgs_t;

extern pthread_mutex_t lock;
extern double session;
extern memoEntry_t *memo;

int sameSchedule(int *first, int *second);
int lookup(int *completedTasks, schedule_t *result);
void store(int *completedTasks, schedule_t result);
int better(schedule_t first, schedule_t second);
int dependenciesMet(int *completedTasks, int taskIndex);
int isDoable(int *completedTasks, int i, double timeRemaining);
schedule_t solve(int *completedTasks);
void *threadHelper(void *args);
void setupDependencies();
<<<<<<< HEAD
=======
int timeTask(task_t *task, double timeLimit, schedule_t idealSched);
>>>>>>> main
void writeSchedule(schedule_t idealSched);