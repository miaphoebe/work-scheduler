#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>

#define MAX_ARGS 7
#define MAX_LINE 256
#define MAX_TASKS 100
#define NUM_THREADS 4

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct task{
    char taskName[MAX_LINE];
    char dueDate[MAX_LINE];
    char dueTime[MAX_LINE];
    double estTimeToComp;
    char dependentOn[MAX_LINE];
    char doBefore[MAX_LINE];
} task_t;

task_t task;

int read_field(FILE *input, char *line){
    char c;

    int i = 0;

    while(i < MAX_LINE -1){
        c = getc(input);
        if(c == EOF){
            if(i == 0){
                return -1;
            }
            break;
        }
        if(c == ';' || c == '\n'){
            break;
        }
        line[i] = c;
        i++;
    }
   
    line[i] = '\0';
   
    return i;
}

int read_task(FILE *input, task_t *task){
    char estTimeToComp[MAX_LINE];
    if(read_field(input, task->taskName) == -1){
        return 0;
    }
    //Reads the fields and checks
    if(read_field(input, task->dueDate) == -1){
        printf("Failed to read dueDate for %s!\n", task->taskName);
        return -1;
    }
    if(read_field(input, task->dueTime) == -1){
        printf("Failed to read dueTime for %s!\n", task->taskName);
        return -1;
    }
    if(read_field(input, estTimeToComp) == -1){
        printf("Failed to read estTimeToComp for %s!\n", task->taskName);
        return -1;
    }
    if(read_field(input, task->dependentOn) == -1){
        printf("Failed to read dependentOn for %s!\n", task->taskName);
        return -1;
    }
    if(read_field(input, task->doBefore) == -1){
        printf("Failed to read doBefore for %s!\n", task->taskName);
        return -1;
    }

    //We used https://www.ibm.com/docs/en/zos/3.2.0?topic=functions-strtod-convert-character-string-double
    //to find the string to double function.
    task->estTimeToComp = strtod(estTimeToComp, NULL);

    return 1;
}

//Checks if the task has no dependency
int notDependent(const char *dependency){
    if(dependency[0] == '\0' || strcmp(dependency, "NULL") == 0){
        return 0;
    }
    return 1;
}

//Returns the index of the task with the given name
int findTask(task_t *task, int numTasks, const char *name){
    for(int i = 0; i < numTasks; i++){
        if(strcmp(task[i].taskName, name) == 0){
            return i;
        }
    }
    return -1;
}

//Checks if the task has dependent
int hasDependent(task_t *tasks, int numTasks, int i){
    if(!notDependent(tasks[i].doBefore)){
        return 1;
    }
    for(int j = 0; j < numTasks; j++){
        if(j != i && strcmp(tasks[j].dependentOn, tasks[i].taskName) == 0){
            return 1;
        }
    }
    return 0;
}

// We used https://www.w3resource.com/c-programming-exercises/structure/c-structure-exercises-6.php 
// to help with date comparisons
struct Date {
    int month;
    int day;
    int year;
} Date;

//calculates the day in the month to make sure the date is valid
int daysInMonth(int month, int year){
    if(month == 02){
        if((year % 4 == 0 && year % 100 != 0) || (year %400 == 0)){
            return 29;
        } else{
            return 28;
        }
    } else if (month == 4 || month == 6 || month == 9 || month == 11){
        return 30;
    } else {
        return 31;
    }
}

// We used https://www.w3schools.com/c/c_date_time.php to understand how to make time and date comparisons.
// Calculates the priority score for the due date by comparing the due date to the current date
int dueDateCalc(char* dueDate){
    int score = 0;

    //The due date split by month, day, and year.
    struct Date deadline; 

    //Checks that the due date is in a valid order
    if(sscanf(dueDate, "%d/%d/%d", &deadline.month, &deadline.day, &deadline.year) != 3){
        printf("Invalid Due Date: %s\n", dueDate);
        return -1;
    }

    //Gets the current date
    time_t currTime = time(NULL);
    struct tm time;
    localtime_r(&currTime, &time);

    struct Date currentDate;
    currentDate.year = time.tm_year + 1900;
    currentDate.month = time.tm_mon + 1; 
    currentDate.day = time.tm_mday;

    //checks that the dates are valid inputs
    if(deadline.month < 1 || deadline.month > 12 || deadline.day < 1 ||
       deadline.day > daysInMonth(deadline.month, deadline.year) || deadline.year < 1){
        printf("Invalid Due Date: %s\n", dueDate);
        return 1;
    }

    int daysBeforeDue = 0;
    struct Date temp = currentDate;

    //Counts the number of days untill the task is due
    while(temp.year < deadline.year || (temp.year == deadline.year && temp.month < deadline.month) 
          || (temp.year == deadline.year && temp.month == deadline.month && temp.day < deadline.day)){
        temp.day++;
        daysBeforeDue++;
        if(temp.day  > daysInMonth(temp.month, temp.year)){
            temp.day = 1;
            temp.month++;
        }
        if(temp.month > 12){
            temp.month = 1;
            temp.year++;
        }
    }

    //Checks if the task is overdue.
    if(currentDate.year > deadline.year || (currentDate.year == deadline.year && currentDate.month > deadline.month) 
       || (currentDate.year == deadline.year && currentDate.month == deadline.month && currentDate.day > deadline.day)){
        score += 50;
    } else if(daysBeforeDue == 0){
        score += 25;
    } else if(daysBeforeDue == 1){
        score += 15;
    } else if(daysBeforeDue <= 3){
        score += 10;
    } else {
        score += 5;
    }

return score;
}

// We used https://www.w3schools.com/c/c_date_time.php to understand how to make time and date comparisons.
// Calculates the priority score for the due time by comparing the due time to the current time
int dueTimeCalc(char* dueTime){
    int score = 0;

    int hour;
    int minute;

    //Checks if the due time is valid and splits the due time into minutes and hours.
    if(sscanf(dueTime, "%d:%d", &hour, &minute) != 2){
        printf("Invalid Due Time: %s\n", dueTime);
        return -1;
    }
    //checks if the time is valid 
    if(hour < 0 || hour > 23 || minute < 0 || minute > 59){
        printf("invalid Due Time: %s\n", dueTime);
        return -1;
    }

    //Gets the current date
    time_t currTime = time(NULL);
    struct tm time;
    localtime_r(&currTime, &time);

    //Converts the time to minutes, so we can compare due time to current time
    int currentMinutes = time.tm_hour * 60 + time.tm_min;
    int minutesDue = hour * 60 + minute;

    int timedifference = minutesDue - currentMinutes;

    //Checks if the task is overdue.
    if(timedifference < 0){
        score += 50;
    } else if(timedifference <= 60){ //Due within an hour
        score += 25;
    } else if(timedifference <= 180){ //Due within 3 hours
        score += 15;
    } else if(timedifference <= 360){ //Due within 6 hours
        score += 10;
    } else { //Due later than 6 hours
        score += 5;
    }

return score;
}

typedef struct threadArgs{
    task_t *tasks; //gives the thread access to the tasks
    int start; //Tells the thread where to start
    int end;//tells the thread where to end
    int numTasks;
    double *score; //The task priority score
} threadArgs_t;

void* threadHelper(void* args){
    threadArgs_t *threadArgs = (threadArgs_t*)args;
    printf("Thread is doing tasks: %d to %d\n", threadArgs->start, threadArgs->end - 1);
    for(int i = threadArgs->start; i < threadArgs->end; i++){
        double totalPriority = 0;

        task_t *task = &threadArgs->tasks[i];

        //check and score the due dates
        //if overdue +50, due today +25, tommorrow +15, next 3 days +10, later +5
        int dateScore = dueDateCalc(task->dueDate);
        if(dateScore == -1){
            pthread_mutex_lock(&lock);
            printf("The date for %s is invalid!\n", task->taskName);
            pthread_mutex_unlock(&lock);
        } else {
            totalPriority += dateScore;
            if(dateScore == 25){
                int timeScore = dueTimeCalc(task->dueTime);
                if(timeScore == -1){
                    pthread_mutex_lock(&lock);
                    printf("The due time for %s is invalid!\n", task->taskName);
                    pthread_mutex_unlock(&lock);
                } else {
                    totalPriority += timeScore;
                }
            } else if (dateScore == 50){ // Task is overdue
                totalPriority += 50;
            }
        }

        if(hasDependent(threadArgs->tasks, threadArgs->numTasks, i)){
            totalPriority += 25;
        }

        //score estTime
        // An hour or less +25, 1-2 hours +15, 2-3 +10, 3 or more +5 
        if(task->estTimeToComp <= 1){
            totalPriority += 25;
        }else if(task->estTimeToComp <= 2){
            totalPriority += 15;
        } else if(task->estTimeToComp <= 3){
            totalPriority += 10;
        } else {
            totalPriority += 5;
        }

        //stores the prioity score
        threadArgs->score[i] = totalPriority;
        pthread_mutex_lock(&lock);
        printf("thread went through task: %s. The Priority is: %0.f\n", task->taskName, totalPriority);
        pthread_mutex_unlock(&lock);
        //Add a print to the file
    }

return NULL;
}

typedef struct taskRank{
    int idx;
    double *score; //The task priority score
    double estTime;
} taskRank_t;

int compareRanks(const void *taska, const void *taskb){
    const taskRank_t *task1 = taska;
    const taskRank_t *task2 = taskb;

    if(task1->score > task2->score){
        return -1;
    } else if(task1->score < task2->score){
        return 1;
    }
    //Checks the estTime to pick the shorter task it they have the same score
    if(task1->estTime > task2->estTime){
        return -1;
    } else if(task1->estTime < task2->estTime){
        return 1;
    }

    return task1->idx - task2->idx;
}

// in main:
// for (task in tasks)
// l make thread that starts with task as highest priority
// pick highest scoring task

int main(int argc, char **argv){
    FILE *input, *schedule;

    input = fopen(argv[1], "r");

    //checks if the file opens
    if(input == NULL){
        perror("failed to open");
        exit(1);
    }

    schedule = fopen("schedule.txt", "w");

    if (schedule == NULL) {
        perror("failed to open");
        exit(1);
    }

    //Setting the max number of tasks the user can have to 100.
    task_t tasks[MAX_TASKS];

    //number of tasks the user has
    int numTasks = 0;

    int result;

    while(numTasks < MAX_TASKS){
        result = read_task(input, &tasks[numTasks]);

        if(result == 0){
            break;
        }
        if(result == -1){
            printf("failed to read task: %d!\n", numTasks);
            fclose(input);
            break;
        }
        numTasks++;
    }
    //This check will proably need to be changed.
    if(numTasks >= MAX_TASKS){
        printf("Your file contains more than 100 tasks. Please use a smaller task file.");
        fclose(input);
        return -1;
    }

    if(numTasks == 0){
        printf("There are no tasks!\n");
        return 1;
    }

    // // thread 1: task 1 then task 2
    // // thread 2: task 2 then task 1
    // // winning thread: most completed tasks

    // // in each thread:
    // // - numCompletable
    // // - dependencies? : true if dependencies work out, 
    // // if ever false, return because thread failed

    double scores[MAX_TASKS];
    int numThreads = NUM_THREADS;
    if(numTasks < NUM_THREADS){
        numThreads = numTasks;
    }

    pthread_t threads[NUM_THREADS];
    threadArgs_t targs[NUM_THREADS];

    //Loops to create the threads
    for(int i = 0; i < numThreads; i++){
        targs[i].tasks = tasks;
        targs[i].start = i * numTasks / numThreads;
        targs[i].end = (i + 1) * numTasks / numThreads;
        targs[i].numTasks = numTasks;
        targs[i].score = scores;
        if(pthread_create(&threads[i], NULL, threadHelper, &targs[i]) != 0){
            perror("pthread_create");
            return 1;
        }
    }
    //Loops to join threads
    for(int j = 0; j < numThreads; j++){
        pthread_join(threads[j], NULL);
    }

    // pthread_t firstHalf;
    // threadArgs_t args1 = {tasks, 0, numTasks / 2, numTasks, scores};
    // pthread_create(&firstHalf, NULL, threadHelper, &args1);

    // pthread_t secondHalf;
    // threadArgs_t args2 = {tasks, numTasks / 2, numTasks, numTasks, scores};
    // pthread_create(&secondHalf, NULL, threadHelper, &args2);
    // //int rc = pthread_create(&thread, NULL, threadHelper, NULL);

    // pthread_join(firstHalf, NULL);
    // pthread_join(secondHalf, NULL);

    printf("This is you new schedule based on the task priority:\n");
    //Print the schedule to the terminal
    //Print the schedule to the file

    int workOnTask = 0;
    printf("Would you like to work on task (ADD TASK NAME)? Type 1 for Yes and 2 for No.\n");
    if(scanf("%d", &workOnTask) == 1 && workOnTask == 1){
        printf("You chose to work on (ADD TASK NAME).\n");
        //Start the timer here!!!
    }

    //If input matches top priority task run timer
    if(workOnTask != 1 && workOnTask != 2){
        printf("Invalid input!\n");
        return -1;
    }

    if(workOnTask == 1){
        printf("You chose to work on TASKNAME.\n");
        //start timer for task
    }

    //Make sure to update the schedule.txt file to have the 
    //Loop print the tasks to the file
    for(int i = 0; i < numTasks; i++){
        fprintf(schedule, "%s:\n", tasks[i].taskName);
        fprintf(schedule, "Due Date: %s\n", tasks[i].dueDate);
        fprintf(schedule, "Due Time: %s\n", tasks[i].dueTime);
        fprintf(schedule, "Estimated Time: %f\n", tasks[i].estTimeToComp);
        fprintf(schedule, "Depenent on: %s\n", tasks[i].dependentOn);
        fprintf(schedule, "Do Before: %s\n\n", tasks[i].doBefore);
    }

    //else move to next top priority task that is not dependent on that task.
    //If all tasks are dependent on top priority tell them they have no choice

    //Start timer for the task running

    //after x amount of time check ask if they are done if they are done mark the task as complete and
    // recorded the time it took to complete and when it was completed.
    //Also ask if they want to stop working, take a break, or start another task

    // if are not done, ask if they want to keep working, take a break, or move to another task


    fclose(input);
    fclose(schedule);
    return 0;

}

