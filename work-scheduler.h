#pragma once
#include <pthread.h>
#include "util.h"

#define NUM_THREADS 4

extern double timeElapsed;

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

/// @brief stores the starting tasks range for each thread and the ideal schedule from that thread
typedef struct threadArgs
{
    task_t *tasks; // gives the thread access to the tasks
    int start;
    int end;
    schedule_t idealSched;
} threadArgs_t;

extern pthread_mutex_t lock; // lock for shared data between threads
extern double session;       // session length
extern memoEntry_t *memo;    // memo list

/// @brief checks if two completed-task arrays are the same or if they can be memo entries
/// @param first
/// @param second
/// @return true if the same, false if not
int sameSchedule(int *first, int *second);

/// @brief searches the memo for the current completed tasks set while holding the lock
/// @param completedTasks
/// @param result
/// @return returns 1 and fills in result if found
int lookup(int *completedTasks, schedule_t *result);

/// @brief adds a solved result to the memo list if unique while holding the lock
/// @param completedTasks
/// @param result
void store(int *completedTasks, schedule_t result);

/// @brief compares two schedules to see which is better.
/// for ties, it compares by due date, due time, and name.
/// @param first
/// @param second
/// @return true if first is better, false otherwise
int better(schedule_t first, schedule_t second);

/// @brief checks if every task the task at taskIndex depends on is complete
/// @param completedTasks
/// @param taskIndex
/// @return true if all dependency requirements are met
int dependenciesMet(int *completedTasks, int taskIndex);

/// @brief checks if a task is doable in the current session
/// @param completedTasks
/// @param i
/// @param timeRemaining
/// @return true if task i isn't done, its dependencies are met, and it fits in the remaining time
int isDoable(int *completedTasks, int i, double timeRemaining);

/// @brief recursively works out remaining time and tries each doable task to find the best result
/// @param completedTasks
/// @return returns the resulting schedule
schedule_t solve(int *completedTasks);

/// @brief the function each thread runs: tries first tasks in the range
/// start to end and saves best schedule as idealSched.
/// @param args
void *threadHelper(void *args);

/// @brief converts dependency inputs into index arrays and checks for cycles
void setupDependencies();

/// @brief runs time for one task
/// @param task
/// @param timeLimit
/// @param idealSched
/// @return 0 on quit and 1 otherwise
int timeTask(task_t *task, double timeLimit, schedule_t idealSched);

/// @brief writes schedule.txt
/// @param idealSched
void writeSchedule(schedule_t idealSched);