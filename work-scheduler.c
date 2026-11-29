#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>

#define MAX_ARGS 7
#define MAX_LINE 256

//void* threadHelper;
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
    //char line[MAX_LINE];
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
    // for (i = 0; 
    //     (i < MAX_LINE - 1) && ((c = getc(input)) != EOF) && c != ';' && c != '\n'; 
    //     i++){

    //    line[i] = c;
    //}

    // if(i == 0 && c == EOF){
    //     return -1;
    // }

    //i++;
    line[i] = '\0';
    
    // line[MAX_LINE - 1] = '\n';
    // for(int i = 0; i < MAX_ARGS; i++){
    //     args[i] = strsep(&line, ";");
    // }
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

typedef struct threadArgs{
    task_t *tasks; //gives the thread access to the tasks
    int start; //Tells the thread where to start
    int end;//tells the thread where to end
    double *score; //The task priority score
} threadArgs_t;

// We used https://www.w3resource.com/c-programming-exercises/structure/c-structure-exercises-6.php 
// to help with date comparisons

struct Date {
    int month;
    int day;
    int year;
} Date;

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

    if(sscanf(dueDate, "%d/%d/%d", &deadline.month, &deadline.day, &deadline.year) != 3){
        printf("Invalid Due Date: %s\n", dueDate);
        return -1;
    }

    //Gets the current date
    time_t currTime = time(NULL);
    struct tm *time = localtime(&currTime);

    //Ensures the computer does or does not take daylight savings into account
    time->tm_isdst = -1;

    struct Date currentDate;
    currentDate.year = time->tm_year + 1900;
    currentDate.month = time->tm_mon;
    currentDate.day = time->tm_mday;


    if(deadline.month < 1 || deadline.month > 12 || deadline.day < 1 ||
        deadline.day > daysInMonth(deadline.month, deadline.year) || deadline.year < 1){
            printf("Invalid Due Date: %s\n", dueDate);
            return 1;
        }
//We used https://www.geeksforgeeks.org/c/difftime-library-function-in-c/ to find a way to get time difference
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

void* threadHelper(void* args){
    threadArgs_t *threadArgs = (threadArgs_t*)args;

    for(int i = threadArgs->start; i < threadArgs->end; i++){
        int totalPriority = 0;

        task_t *task = &threadArgs->tasks[i];

        //Calculates the priority score
        //point options 5, 10, 15, 25

        //check and score the due dates
        //if due today +25, tommorrow +15, next 3 days +10, later +5
        int dateScore = dueDateCalc(task->dueDate);
        if(dateScore != -1){
            totalPriority += dateScore;
        }

        //check and score the due time
        //If due close to curr time/sameday +25, due sometime tommorrow +15, next 3 days +10, later +5

        //check and score the dependOn
        //If the task depends on Another task depends on this task +25, no dependinces 0, on finished prereq -25

        //Check and score the doBefore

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
    }
return NULL;
}
// in main:
// for (task in tasks)
// l make thread that starts with task as highest priority
// pick highest scoring task

int main(int argc, char **argv){
    FILE *input, *schedule;

    input = fopen(argv[1], "r");

    //const char delim[] = ";";

    //char* args[MAX_ARGS];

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
    task_t tasks[100];
//number of tasks the user has
    int numTasks = 0;

    int result;

    while(numTasks < 100){
        result = read_task(input, &tasks[numTasks]);

        if(result == 0){
            break;
        }
        if(result == -1){
            printf("failed to read task (%d)!\n", numTasks);
            break;
        }
        numTasks++;
    }
    //This check will proably need to be changed.
    if(numTasks >= 100){
        printf("Your file contains more than 100 tasks. Please use a smaller task file.");
        return -1;
    }

    //Loop print the tasks to the file
    for(int i = 0; i < numTasks; i++){
        fprintf(schedule, "%s:\n", tasks[i].taskName);
        fprintf(schedule, "Due Date: %s\n", tasks[i].dueDate);
        fprintf(schedule, "Due Time: %s\n", tasks[i].dueTime);
        fprintf(schedule, "Estimated Time: %f\n", tasks[i].estTimeToComp);
        fprintf(schedule, "Depenent on: %s\n", tasks[i].dependentOn);
        fprintf(schedule, "Do Before: %s\n\n", tasks[i].doBefore);
    }

    // threads!!
    double scores[100];

    pthread_t firstHalf;
    threadArgs_t args1 = {tasks, 0, numTasks / 2, scores};
    pthread_create(&firstHalf, NULL, threadHelper, &args1);

    pthread_t secondHalf;
    threadArgs_t args2 = {tasks, numTasks / 2, numTasks, scores};
    pthread_create(&secondHalf, NULL, threadHelper, &args2);
    //int rc = pthread_create(&thread, NULL, threadHelper, NULL);

    pthread_join(firstHalf, NULL);
    pthread_join(secondHalf, NULL);


    // // task 1
    // // task 2

    // // thread 1: task 1 then task 2
    // // thread 2: task 2 then task 1
    // // winning thread: most completed tasks

    // // in each thread:
    // // - numCompletable
    // // - dependencies? : true if dependencies work out, 
    // // if ever false, return because thread failed

    // FILE *schedule = fopen("schedule.txt", "w");

    // if (schedule == NULL) {
    //     perror("failed to open");
    //     return 1;
    // }
    // fprintf(schedule, "hi");

    fclose(input);
    fclose(schedule);
    return 0;

}

