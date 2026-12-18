#include "work-scheduler.h"
#include "util.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>

int main(int argc, char **argv)
{
    long checkIns;
    if (argc != 3 && argc != 4)
    {
        fprintf(stderr, "Usage: ./work-scheduler inputFile studySessionLength [numCheckIns]");
        return 1;
    }
    session = number(argv[2]);
    if (argc == 4)
    {
        char *end;
        checkIns = strtol(argv[3], &end, 10);
        if (end == argv[3] || *end != '\0' || checkIns <= 0)
        {
            perror("Invalid number of check-ins");
        }
    }

    FILE *input, *completed;
    input = fopen(argv[1], "r");
    // NOTE: if you want to save the completed tasks file between sessions
    // to have the program remove completed tasks from the schedule options,
    // removed the opening and closing of completed from here.
    // Right now, it resets each time so we could test it.
    completed = fopen("completed_tasks.txt", "w+");
    if (input == NULL)
    {
        perror("Failed to open input file");
        return 1;
    }
    if (completed != NULL)
    {
        fclose(completed);
    }
    else
    {
        perror("Failed to open completed tasks file");
        return 1;
    }

    task_t workingTasks[MAX_TASKS] = {0};
    tasks = workingTasks;
    task_t task = {0};
    int result;
    while ((result = read_task(input, &task)) != 0)
    {
        if (result == -1)
        {
            printf("failed to read task: %d!\n", numTasks);
            fclose(input);
            return 1;
        }
        if (result == 2)
        {
            continue;
        }
        if (numTasks >= MAX_TASKS)
        {
            printf("Too many tasks");
            fclose(input);
            return 1;
        }
        tasks[numTasks] = task;
        numTasks++;
    }

    if (numTasks == 0)
    {
        printf("There are no tasks!\n");
        return 1;
    }

    fclose(input);
    readCompletedTasks();
    setupDependencies();

    // split starting tasks among NUM_THREADS threads
    pthread_t threads[NUM_THREADS];
    threadArgs_t args[NUM_THREADS];
    for (int i = 0; i < NUM_THREADS; i++)
    {
        args[i].tasks = tasks;
        args[i].start = i * numTasks / NUM_THREADS;
        args[i].end = (i + 1) * numTasks / NUM_THREADS;
        if (pthread_create(&threads[i], NULL, threadHelper, &args[i]) != 0)
        {
            perror("Failed creating thread");
        }
    }
    // Wait for each thread and compare its best schedule with the others.
    schedule_t idealSched = {0};
    for (int i = 0; i < NUM_THREADS; i++)
    {
        if (pthread_join(threads[i], NULL) != 0)
        {
            perror("Failed joining thread");
        }
        if (better(args[i].idealSched, idealSched))
        {
            idealSched = args[i].idealSched;
        }
    }
    writeSchedule(idealSched);

    printf("Your schedule has %d task(s):\n", idealSched.taskCount);
    for (int i = 0; i < idealSched.taskCount; i++)
    {
        int taskIndex = idealSched.taskOrder[i];
        printf("%d. %s\n", i + 1, tasks[taskIndex].taskName);
    }

    // Free memo after threads complete
    while (memo != NULL)
    {
        memoEntry_t *next = memo->next;
        free(memo);
        memo = next;
    }
    pthread_mutex_destroy(&lock);

    double sessions = session * 3600.0 / checkIns;

    // Will time each task in the ideal schedule as the user completes them.
    for (int i = 0; i < idealSched.taskCount; i++)
    {
        if (timeElapsed >= session)
        {
            printf("Your work session has ended.\n");
            break;
        }

        int taskIndex = idealSched.taskOrder[i];
        int result = timeTask(&tasks[taskIndex], sessions, idealSched);

        writeSchedule(idealSched);

        if (result == 0)
        {
            printf("The program stopped. Your schedule has been saved.\n");
            break;
        }

        if (i == idealSched.taskCount - 1 && timeElapsed < session)
        {
            printf("You have no other tasks in your schedule");
            break;
        }
    }

    printf("\nTasks completed this session:\n");
    int count = 0;
    for (int i = 0; i < numTasks; i++)
    {
        if (tasks[i].completed)
        {
            printf("%s: %f hours\n", tasks[i].taskName, tasks[i].timeToCompletion);
            count++;
        }
    }
    printf("Total completed: %d\n", count);

    return 0;
}
