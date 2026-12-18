#pragma once
#include <stdio.h>

#define MAX_ARGS 7
#define MAX_LINE 256
#define MAX_TASKS 100

// struct for a single task
typedef struct task
{
    char taskName[MAX_LINE];
    char dueDateInput[MAX_LINE];
    char dueTimeInput[MAX_LINE];
    double estTimeToComp;
    char dependentOnInput[MAX_LINE]; // Name read from the input file
    char doBeforeInput[MAX_LINE];    // Name read from the input file
    double timeSpent;
    double timeRemaining;
    int dueDate; // Date stored as YYYYMMDD
    int dueTime; // Time stored as HHMM
    int dependencies[MAX_TASKS];
    int doBefore[MAX_TASKS];
    int completed;
    char completedDate[MAX_LINE];
    char completedTime[MAX_LINE];
    double timeToCompletion;
} task_t;

extern task_t *tasks;
extern int numTasks;
extern int fieldEnd;

/// @brief converts a string to double for the session length and time spent
/// @param field string to convert
/// @return double
double number(char *field);

/// @brief given a month and year, determines how many days are in the month
/// @param month
/// @param year
/// @return returns how many days are in a month
int daysInMonth(int month, int year);

/// @brief stores the date and time strings as integers of the form YYYYMMDD and HHMM
/// @param task
void dueDateCalc(task_t *task);

/// @brief reads a single field from the input file
/// @param input
/// @param line
/// @return returns the length or -1 for EOF
int read_field(FILE *input, char *line);

/// @brief builds a single task from the fields in the input file on a single line
/// @param input
/// @param task
/// @return
int read_task(FILE *input, task_t *task);

/// @brief finds a task's index in the tasks array by naame
/// @param name the name of the task
/// @return returns the index or -1 if the task is not found
int findTask(char *name);

/// @brief reads the completed_tasks.txt file and marks each task listed there as complete
void readCompletedTasks();

/// @brief sets a completed task to complete and records date and time
/// @param task completed task
void markCompleted(task_t *task);
