#include "util.h"
#include "work-scheduler.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>

task_t *tasks;
int numTasks = 0;

// We used https://www.w3resource.com/c-programming-exercises/structure/c-structure-exercises-6.php
// to help with date comparisons
struct Date
{
    int month;
    int day;
    int year;
} Date;

// Converts a valid num string to hours
double number(char *field)
{
    char *end;
    double value = strtod(field, &end);
    return value;
}

// calculates the day in the month to make sure the date is valid
int daysInMonth(int month, int year)
{
    if (month == 02)
    {
        if ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))
        {
            return 29;
        }
        else
        {
            return 28;
        }
    }
    else if (month == 4 || month == 6 || month == 9 || month == 11)
    {
        return 30;
    }
    else
    {
        return 31;
    }
}

// Validates due date and stores date and time
// we used https://stackoverflow.com/questions/12071342/reading-a-date-with-sscanf
void dueDateCalc(task_t *task)
{
    char *date = task->dueDateInput;
    char *time = task->dueTimeInput;
    int month = 0, day = 0, year = 0, hour = 0, minute = 0;
    char extra;
    if (sscanf(date, "%2d/%2d/%4d%c", &month, &day, &year, &extra) != 3 ||
        sscanf(time, "%2d:%2d%c", &hour, &minute, &extra) != 2 ||
        month < 1 || month > 12 || year < 1 || day < 1 ||
        day > daysInMonth(month, year) || hour < 0 || hour > 23 || minute < 0 || minute > 59)
    {
        printf("Invalid due date or time\n");
    }
    // Convert to ints for comparison
    task->dueDate = year * 10000 + month * 100 + day;
    task->dueTime = hour * 100 + minute;
}

int fieldEnd; // delimiter read by read_field (for main)

int read_field(FILE *input, char *line)
{
    int c;

    int i = 0;
    fieldEnd = EOF;
    line[0] = '\0';

    while (i < MAX_LINE - 1)
    {
        c = getc(input);
        if (c == EOF)
        {
            if (i == 0)
            {
                return -1;
            }
            break;
        }
        if (c == ';' || c == '\n')
        {
            fieldEnd = c;
            break;
        }
        line[i] = c;
        i++;
    }

    line[i] = '\0';

    return i;
}

int read_task(FILE *input, task_t *task)
{
    char estTimeToComp[MAX_LINE];
    if (read_field(input, task->taskName) == -1)
    {
        return 0;
    }
    // Reads the fields and checks
    if (read_field(input, task->dueDateInput) == -1)
    {
        printf("Failed to read dueDate for %s!\n", task->taskName);
        return -1;
    }
    if (read_field(input, task->dueTimeInput) == -1)
    {
        printf("Failed to read dueTime for %s!\n", task->taskName);
        return -1;
    }
    if (read_field(input, estTimeToComp) == -1)
    {
        printf("Failed to read estTimeToComp for %s!\n", task->taskName);
        return -1;
    }
    if (read_field(input, task->dependentOnInput) == -1)
    {
        printf("Failed to read dependentOn for %s!\n", task->taskName);
        return -1;
    }

    // The last dependency field may be empty, including at EOF.
    read_field(input, task->doBeforeInput);
    task->timeSpent = 0;
    if (fieldEnd == ';')
    {
        char timeSpent[MAX_LINE] = "";
        if (read_field(input, timeSpent) != -1)
        {
            if (timeSpent[0] != '\0')
            {
                task->timeSpent = number(timeSpent);
            }
        }
    }

    // We used https://www.ibm.com/docs/en/zos/3.2.0?topic=functions-strtod-convert-character-string-double
    // to find the string to double function.
    task->estTimeToComp = strtod(estTimeToComp, NULL);
    // task->estTimeToComp = number(estTimeToComp);
    task->timeRemaining = task->estTimeToComp - task->timeSpent;
    if (task->timeRemaining < 0)
    {
        task->timeRemaining = 0;
    }
    dueDateCalc(task);
    return 1;
}

// Returns the index of the task with the given name
int findTask(char *name)
{
    for (int i = 0; i < numTasks; i++)
    {
        if (strcmp(tasks[i].taskName, name) == 0)
        {
            return i;
        }
    }
    return -1;
}

// Mark tasks from previous sessions using the existing tasks array.
void readCompletedTasks()
{
    FILE *completed = fopen("completed_tasks.txt", "a+");
    if (completed == NULL)
    {
        perror("Failed to open completed tasks file");
        exit(1);
    }
    rewind(completed); // https://www.geeksforgeeks.org/c/rewind-in-c/
    task_t task = {0};
    int result;
    while ((result = read_task(completed, &task)) == 1)
    {
        int index = findTask(task.taskName);
        if (index != -1)
        {
            tasks[index].completed = 1;
        }
    }
    if (result == -1 || ferror(completed))
    {
        fprintf(stderr, "Failed to read completed tasks\n");
        fclose(completed);
        exit(1);
    }
    fclose(completed);
}

// Save the date, time, and actual hours when a task is completed.
void markCompleted(task_t *task)
{
    if (task->completed)
    {
        return;
    }
    time_t now = time(NULL);
    // for converting times and dates: https://stackoverflow.com/questions/44768107/c-how-to-obtain-a-time-in-c-using-a-struct
    struct tm *date = localtime(&now);
    if (date == NULL ||
        strftime(task->completedDate, MAX_LINE, "%m/%d/%Y", date) == 0 ||
        strftime(task->completedTime, MAX_LINE, "%H:%M", date) == 0)
    {
        fprintf(stderr, "Failed to get completion date and time\n");
        exit(1);
    }
    task->timeToCompletion = task->timeSpent;
    FILE *completed = fopen("completed_tasks.txt", "a");
    if (completed == NULL)
    {
        perror("Failed to open completed tasks file");
        exit(1);
    }
    int result = fprintf(completed, "%s;%s;%s;%.9f;%s;%s\n",
                         task->taskName, task->completedDate, task->completedTime,
                         task->timeToCompletion, task->dependentOnInput, task->doBeforeInput);
    if (fclose(completed) != 0 || result < 0)
    {
        fprintf(stderr, "Failed writing completed task\n");
        exit(1);
    }
    task->completed = 1;
    task->timeRemaining = 0;
}
