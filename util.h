#pragma once
#include <stdio.h>

#define MAX_ARGS 7
#define MAX_LINE 256
#define MAX_TASKS 100

<<<<<<< HEAD
typedef struct task
{
=======
typedef struct task {
>>>>>>> main
    char taskName[MAX_LINE];
    char dueDateInput[MAX_LINE];
    char dueTimeInput[MAX_LINE];
    double estTimeToComp;
    char dependentOnInput[MAX_LINE]; // Name read from the input file
<<<<<<< HEAD
    char doBeforeInput[MAX_LINE];    // Name read from the input file
=======
    char doBeforeInput[MAX_LINE]; // Name read from the input file
>>>>>>> main
    double timeSpent;
    double timeRemaining;
    int dueDate; // Date stored as YYYYMMDD
    int dueTime; // Time stored as HHMM
<<<<<<< HEAD
    int dependencies[MAX_TASKS];
    int doBefore[MAX_TASKS];
=======
    int dependencies[MAX_TASKS]; 
    int doBefore[MAX_TASKS]; 
>>>>>>> main
    int completed;
    char completedDate[MAX_LINE];
    char completedTime[MAX_LINE];
    double timeToCompletion;
} task_t;

extern task_t *tasks;
extern int numTasks;
extern int fieldEnd;

double number(char *field);
int daysInMonth(int month, int year);
void dueDateCalc(task_t *task);
int read_field(FILE *input, char *line);
int read_task(FILE *input, task_t *task);
int findTask(char *name);
void readCompletedTasks();
<<<<<<< HEAD
void markCompleted(task_t *task);
double timeTask(task_t *task);
=======
void markCompleted(task_t *task);
>>>>>>> main
