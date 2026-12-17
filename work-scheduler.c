#include "work-scheduler.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
double session;
memoEntry_t *memo = NULL;

// Checks if two schedules have completed the same set of tasks.
int sameSchedule(int *first, int *second)
{
    for (int i = 0; i < numTasks; i++)
    {
        if (first[i] != second[i])
        {
            return 0;
        }
    }
    return 1;
}

// Search the shared linked list for a state that has already been evaluated.
// The lock prevents another thread from modifying the list during the search.
int lookup(int *completedTasks, schedule_t *result)
{
    pthread_mutex_lock(&lock);
    memoEntry_t *curr = memo;
    while (curr != NULL)
    {
        if (sameSchedule(curr->completedTasks, completedTasks))
        {
            *result = curr->currSched;
            pthread_mutex_unlock(&lock);
            return 1;
        }
        curr = curr->next;
    }
    pthread_mutex_unlock(&lock);
    return 0;
}

// Add a solved state to the front of the shared linked list.
void store(int *completedTasks, schedule_t result)
{
    pthread_mutex_lock(&lock);
    // Another thread may have already stored this state.
    for (memoEntry_t *curr = memo; curr != NULL; curr = curr->next)
    {
        if (sameSchedule(curr->completedTasks, completedTasks))
        {
            pthread_mutex_unlock(&lock);
            return;
        }
    }
    memoEntry_t *entry = malloc(sizeof(memoEntry_t));
    if (entry == NULL)
    {
        perror("Failed to allocate memo entry");
        pthread_mutex_unlock(&lock);
        return;
    }
    for (int i = 0; i < numTasks; i++)
    {
        entry->completedTasks[i] = completedTasks[i];
    }
    entry->currSched = result;
    entry->next = memo;
    memo = entry;
    pthread_mutex_unlock(&lock);
}

// Maximizes completed tasks first, then compares task priority.
int better(schedule_t first, schedule_t second)
{
    if (first.taskCount != second.taskCount)
    {
        return first.taskCount > second.taskCount;
    }
    if (first.taskCount == 0)
    {
        return 0;
    }
    if (second.taskCount == 0)
    {
        return 1;
    }
    task_t *a = &tasks[first.taskOrder[0]];
    task_t *b = &tasks[second.taskOrder[0]];
    if (a->dueDate != b->dueDate)
    {
        return a->dueDate < b->dueDate;
    }
    if (a->dueTime != b->dueTime)
    {
        return a->dueTime < b->dueTime;
    }
    if (a->timeRemaining != b->timeRemaining)
    {
        return a->timeRemaining < b->timeRemaining;
    }
    return strcmp(a->taskName, b->taskName) < 0;
}

// A task is available only if every prerequisite is marked as completed.
int dependenciesMet(int *completedTasks, int taskIndex)
{
    for (int i = 0; i < numTasks; i++)
    {
        if ((tasks[taskIndex].dependencies[i] || tasks[i].doBefore[taskIndex]) && !completedTasks[i] && !tasks[i].completed)
        {
            return 0;
        }
    }
    return 1;
}

// Checks that a task is unfinished, available, and can be done in remaining time
int isDoable(int *completedTasks, int i, double timeRemaining)
{
    return !tasks[i].completed && !completedTasks[i] && dependenciesMet(completedTasks, i) &&
           tasks[i].timeRemaining <= timeRemaining + 0.000001;
}

// Each thread has its own currOrder array (0 = unfinished, 1 = completed). Remaining time is determined by
// which tasks are completed, so only the currOrder array is needed as a memo key.
schedule_t solve(int *completedTasks)
{
    // The same completed set always has the same remaining time.
    double timeLeft = session;
    for (int i = 0; i < numTasks; i++)
    {
        if (completedTasks[i])
        {
            timeLeft -= tasks[i].timeRemaining;
        }
    }
    schedule_t idealSched = {0};
    if (lookup(completedTasks, &idealSched))
    {
        return idealSched;
    }
    idealSched.taskCount = 0;
    for (int i = 0; i < numTasks; i++)
    {
        if (isDoable(completedTasks, i, timeLeft))
        {
            // Temporarily complete this task and explore what can follow it.
            completedTasks[i] = 1;
            schedule_t child = solve(completedTasks);
            completedTasks[i] = 0; // Undo the choice before trying another task.
            // Put the current task before the best schedule found recursively.
            schedule_t candidate = {0};
            candidate.taskCount = child.taskCount + 1;
            candidate.taskOrder[0] = i;
            candidate.totalTime = tasks[i].timeRemaining + child.totalTime;
            for (int j = 0; j < child.taskCount; j++)
            {
                candidate.taskOrder[j + 1] = child.taskOrder[j];
            }
            if (better(candidate, idealSched))
            {
                idealSched = candidate;
            }
        }
    }
    store(completedTasks, idealSched);
    return idealSched;
}

// Each worker tries its assigned starting tasks and saves its best schedule.
void *threadHelper(void *args)
{
    threadArgs_t *threadArgs = (threadArgs_t *)args;
    int completedTasks[MAX_TASKS] = {0};
    threadArgs->idealSched = (schedule_t){0};
    // Only the first task is restricted to this thread's range.
    for (int i = threadArgs->start; i < threadArgs->end; i++)
    {
        if (isDoable(completedTasks, i, session))
        {
            // Temporarily complete this task and explore what can follow it.
            completedTasks[i] = 1;
            schedule_t child = solve(completedTasks);
            completedTasks[i] = 0; // Undo the choice before trying another task.
            // Put the current task before the best schedule found recursively.
            schedule_t candidate = {0};
            candidate.taskCount = child.taskCount + 1;
            candidate.taskOrder[0] = i;
            candidate.totalTime = tasks[i].timeRemaining + child.totalTime;
            for (int j = 0; j < child.taskCount; j++)
            {
                candidate.taskOrder[j + 1] = child.taskOrder[j];
            }
            if (better(candidate, threadArgs->idealSched))
            {
                threadArgs->idealSched = candidate;
            }
        }
    }
    return NULL;
}

// Build the two dependency arrays after all task names have been read.
void setupDependencies()
{
    for (int i = 0; i < numTasks; i++)
    {
        int before = findTask(tasks[i].dependentOnInput);
        int after = findTask(tasks[i].doBeforeInput);
        if (before != -1)
        {
            tasks[i].dependencies[before] = 1;
        }
        if (after != -1)
        {
            tasks[i].doBefore[after] = 1;
        }
    }
    // check for cycles
    int completedTasks[MAX_TASKS] = {0};
    for (int i = 0; i < numTasks; i++)
    {
        completedTasks[i] = tasks[i].completed;
    }
    for (int i = 0; i < numTasks; i++)
    {
        if (tasks[i].completed)
        {
            continue;
        }
        int cycle = 0;
        for (int j = 0; j < numTasks; j++)
        {
            if (!completedTasks[j] && dependenciesMet(completedTasks, j))
            {
                completedTasks[j] = 1;
                cycle = 1;
                break;
            }
        }
        if (!cycle)
        {
            fprintf(stderr, "Cycle in task dependency\n");
            exit(1);
        }
    }
}

// Only main calls this function, after all four threads have finished.
// No candidate schedules are written to disk.
void writeSchedule(schedule_t idealSched)
{
    FILE *schedule = fopen("schedule.txt", "w");
    if (schedule == NULL)
    {
        perror("Failed to open schedule file");
        exit(1);
    }
    int remainingCount = 0;
    double remainingTime = 0;
    for (int j = 0; j < idealSched.taskCount; j++)
    {
        task_t *task = &tasks[idealSched.taskOrder[j]];
        if (!task->completed)
        {
            if (session <= 0 || remainingTime + task->timeRemaining > session + 0.000001)
            {
                break;
            }
            remainingCount++;
            remainingTime += task->timeRemaining;
        }
    }
    fprintf(schedule, "Tasks scheduled: %d\n\n", remainingCount);
    int printed = 0;
    for (int j = 0; j < idealSched.taskCount && printed < remainingCount; j++)
    {
        task_t *task = &tasks[idealSched.taskOrder[j]];
        if (task->completed)
        {
            continue;
        }
        printed++;
        fprintf(schedule, "%s:\n", task->taskName);
        fprintf(schedule, "Due Date: %s\n", task->dueDateInput);
        fprintf(schedule, "Due Time: %s\n", task->dueTimeInput);
        fprintf(schedule, "Estimated Time: %f\n", task->estTimeToComp);
        fprintf(schedule, "Time Spent: %f\n", task->timeSpent);
        fprintf(schedule, "Remaining Time: %f\n", task->timeRemaining);
        fprintf(schedule, "Dependent on: %s\n", task->dependentOnInput);
        fprintf(schedule, "Do Before: %s\n\n", task->doBeforeInput);
    }
    double timeLeft = session - remainingTime;
    if (timeLeft < 0)
    {
        timeLeft = 0; // Ignore tiny floating-point rounding errors.
    }
    fprintf(schedule, "Unused session time: %f hours\n", timeLeft);
    int error = ferror(schedule);
    if (fclose(schedule) != 0 || error)
    {
        perror("Failed writing schedule");
    }
}