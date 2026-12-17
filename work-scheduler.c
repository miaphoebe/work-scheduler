#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>

#define MAX_ARGS 7
#define MAX_LINE 256
#define MAX_TASKS 100
#define NUM_THREADS 4

double sessionElapsed = 0;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct task{
    char taskName[MAX_LINE];
    char dueDateInput[MAX_LINE];
    char dueTimeInput[MAX_LINE];
    double estTimeToComp;
    char dependentOnInput[MAX_LINE]; // Name read from the input file
    char doBeforeInput[MAX_LINE]; // Name read from the input file
    double timeSpent;
    double timeRemaining;
    int completed;
    int dueDate; // Date stored as YYYYMMDD
    int dueTime; // Time stored as HHMM
    int dependencies[MAX_TASKS]; 
    int doBefore[MAX_TASKS]; 
} task_t;

// Stores a possible schedule in the order its tasks should be completed.
// Each element of taskOrder is an index into the tasks array.
typedef struct schedule{
    int taskCount;
    int taskOrder[MAX_TASKS];
    double totalTime;
} schedule_t;

// Each memo entry remembers the best remaining schedule for a set of completed tasks.
typedef struct memoEntry{
    int completedTasks[MAX_TASKS];
    schedule_t currSched;
    struct memoEntry *next;
} memoEntry_t;

typedef struct threadArgs{
    task_t *tasks; //gives the thread access to the tasks
    int start;
    int end;
    schedule_t idealSched;
} threadArgs_t;

task_t *tasks;
int numTasks = 0;
double session;
memoEntry_t *memo = NULL;

// We used https://www.w3resource.com/c-programming-exercises/structure/c-structure-exercises-6.php 
// to help with date comparisons
struct Date {
    int month;
    int day;
    int year;
} Date;

// Converts a valid num string to hours 
double number(char *field){
    char *end;
    double value = strtod(field, &end);
    return value;
}

// calculates the day in the month to make sure the date is valid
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

// Validates due date and stores date and time
// we used https://stackoverflow.com/questions/12071342/reading-a-date-with-sscanf
void dueDateCalc(task_t *task){
    char *date = task->dueDateInput;
    char *time = task->dueTimeInput;
    int month = 0, day = 0, year = 0, hour = 0, minute = 0;
    char extra;
    if(sscanf(date, "%2d/%2d/%4d%c", &month, &day, &year, &extra) != 3 ||
        sscanf(time, "%2d:%2d%c", &hour, &minute, &extra) != 2 ||
        month < 1 || month > 12 || year < 1 || day < 1 ||
        day > daysInMonth(month, year) || hour < 0 || hour > 23 || minute < 0 || minute > 59){
        printf("Invalid due date or time\n");
    }
    // Convert to ints for comparison
    task->dueDate = year * 10000 + month * 100 + day;
    task->dueTime = hour * 100 + minute;
}


int fieldEnd; // delimiter read by read_field (for main)

int read_field(FILE *input, char *line){
    int c;

    int i = 0;
    fieldEnd = EOF;
    line[0] = '\0';

    while(i < MAX_LINE -1){
        c = getc(input);
        if(c == EOF){
            if(i == 0){
                return -1;
            }
            break;
        }
        if(c == ';' || c == '\n'){
            fieldEnd = c;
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
    // Reads the fields and checks
    if(read_field(input, task->dueDateInput) == -1){
        printf("Failed to read dueDate for %s!\n", task->taskName);
        return -1;
    }
    if(read_field(input, task->dueTimeInput) == -1){
        printf("Failed to read dueTime for %s!\n", task->taskName);
        return -1;
    }
    if(read_field(input, estTimeToComp) == -1){
        printf("Failed to read estTimeToComp for %s!\n", task->taskName);
        return -1;
    }
    if(read_field(input, task->dependentOnInput) == -1){
        printf("Failed to read dependentOn for %s!\n", task->taskName);
        return -1;
    }
    // if(read_field(input, task->doBeforeInput) == -1){
    //     printf("Failed to read doBefore for %s!\n", task->taskName);
    //     return -1;
    // }

    // The last dependency field may be empty, including at EOF.
    read_field(input, task->doBeforeInput);
    task->timeSpent = 0;
    if(fieldEnd == ';'){
        char timeSpent[MAX_LINE] = "";
        if(read_field(input, timeSpent) != -1){
            if(timeSpent[0] != '\0'){
                task->timeSpent = number(timeSpent);
            }
        }
    }

    // We used https://www.ibm.com/docs/en/zos/3.2.0?topic=functions-strtod-convert-character-string-double
    // to find the string to double function.
    task->estTimeToComp = strtod(estTimeToComp, NULL);
    //task->estTimeToComp = number(estTimeToComp);
    task->timeRemaining = task->estTimeToComp - task->timeSpent;
    if(task->timeRemaining < 0){
        task->timeRemaining = 0;
    }
    dueDateCalc(task);
    return 1;
}

// Checks if two schedules have completed the same set of tasks.
int sameSchedule(int *first, int *second){
    for(int i = 0; i < numTasks; i++){
        if(first[i] != second[i]){
            return 0;
        }
    }
    return 1;
}

// Search the shared linked list for a state that has already been evaluated.
// The lock prevents another thread from modifying the list during the search.
int lookup(int *completedTasks, schedule_t *result){
    pthread_mutex_lock(&lock);
    memoEntry_t *curr = memo;
    while(curr != NULL){
        if(sameSchedule(curr->completedTasks, completedTasks)){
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
void store(int *completedTasks, schedule_t result){
    pthread_mutex_lock(&lock);
    // Another thread may have already stored this state.
    for(memoEntry_t *curr = memo; curr != NULL; curr = curr->next){
        if(sameSchedule(curr->completedTasks, completedTasks)){
            pthread_mutex_unlock(&lock);
            return;
        }
    }
    memoEntry_t *entry = malloc(sizeof(memoEntry_t));
    if(entry == NULL){
        perror("Failed to allocate memo entry");
        pthread_mutex_unlock(&lock);
        return;
    }
    for(int i = 0; i < numTasks; i++){
        entry->completedTasks[i] = completedTasks[i];
    }
    entry->currSched = result;
    entry->next = memo;
    memo = entry;
    pthread_mutex_unlock(&lock);
}

// Maximizes completed tasks first, then compares task priority.
int better(schedule_t first, schedule_t second){
    if(first.taskCount != second.taskCount){
        return first.taskCount > second.taskCount;
    }
    if(first.taskCount == 0){
        return 0;
    }
    if(second.taskCount == 0){
        return 1;
    }
    task_t *a = &tasks[first.taskOrder[0]];
    task_t *b = &tasks[second.taskOrder[0]];
    if(a->dueDate != b->dueDate){
        return a->dueDate < b->dueDate;
    }
    if(a->dueTime != b->dueTime){
        return a->dueTime < b->dueTime;
    }
    if(a->timeRemaining != b->timeRemaining){
        return a->timeRemaining < b->timeRemaining;
    }
    return strcmp(a->taskName, b->taskName) < 0;
}

// A task is available only if every prerequisite is marked as completed.
int dependenciesMet(int *completedTasks, int taskIndex){
    for(int i = 0; i < numTasks; i++){
        if((tasks[taskIndex].dependencies[i] || tasks[i].doBefore[taskIndex])
            && !completedTasks[i]){
            return 0;
        }
    }
    return 1;
}


// Checks that a task is unfinished, available, and can be done in remaining time
int isDoable(int *completedTasks, int i, double timeRemaining){
    return !completedTasks[i] && dependenciesMet(completedTasks, i) &&
        tasks[i].timeRemaining <= timeRemaining + 0.000001;
}

// Returns the index of the task with the given name
int findTask(char *name){
    for(int i = 0; i < numTasks; i++){
        if(strcmp(tasks[i].taskName, name) == 0){
            return i;
        }
    }
    return -1;
}

// Each thread has its own currOrder array (0 = unfinished, 1 = completed). Remaining time is determined by
// which tasks are completed, so only the currOrder array is needed as a memo key.
schedule_t solve(int *completedTasks){
    // The same completed set always has the same remaining time.
    double timeLeft = session;
    for(int i = 0; i < numTasks; i++){
        if(completedTasks[i]){
            timeLeft -= tasks[i].timeRemaining;
        }
    }
    schedule_t idealSched = {0};
    if(lookup(completedTasks, &idealSched)){
        return idealSched;
    }
    idealSched.taskCount = 0;
    for(int i = 0; i < numTasks; i++){
        if(isDoable(completedTasks, i, timeLeft)){
            // Temporarily complete this task and explore what can follow it.
            completedTasks[i] = 1;
            schedule_t child = solve(completedTasks);
            completedTasks[i] = 0; // Undo the choice before trying another task.
            // Put the current task before the best schedule found recursively.
            schedule_t candidate = {0};
            candidate.taskCount = child.taskCount + 1;
            candidate.taskOrder[0] = i;
            candidate.totalTime = tasks[i].timeRemaining + child.totalTime;
            for(int j = 0; j < child.taskCount; j++){
                candidate.taskOrder[j + 1] = child.taskOrder[j];
            }
            if(better(candidate, idealSched)){
                idealSched = candidate;
            }
        }
    }
    store(completedTasks, idealSched);
    return idealSched;
}

// Each worker tries its assigned starting tasks and saves its best schedule.
void* threadHelper(void* args){
    threadArgs_t *threadArgs = (threadArgs_t*)args;
    int completedTasks[MAX_TASKS] = {0};
    threadArgs->idealSched = (schedule_t){0};
    // Only the first task is restricted to this thread's range.
    for(int i = threadArgs->start; i < threadArgs->end; i++){
        if(isDoable(completedTasks, i, session)){
            // Temporarily complete this task and explore what can follow it.
            completedTasks[i] = 1;
            schedule_t child = solve(completedTasks);
            completedTasks[i] = 0; // Undo the choice before trying another task.
            // Put the current task before the best schedule found recursively.
            schedule_t candidate = {0};
            candidate.taskCount = child.taskCount + 1;
            candidate.taskOrder[0] = i;
            candidate.totalTime = tasks[i].timeRemaining + child.totalTime;
            for(int j = 0; j < child.taskCount; j++){
                candidate.taskOrder[j + 1] = child.taskOrder[j];
            }
            if(better(candidate, threadArgs->idealSched)){
                threadArgs->idealSched = candidate;
            }
        }
    }
    return NULL;
}

// Build the two dependency arrays after all task names have been read.
void setupDependencies(){
    for(int i = 0; i < numTasks; i++){
        int before = findTask(tasks[i].dependentOnInput);
        int after = findTask(tasks[i].doBeforeInput);
        if(before != -1){
            tasks[i].dependencies[before] = 1;
        }
        if(after != -1){
            tasks[i].doBefore[after] = 1;
        }
    }
    // check for cycles
    int completedTasks[MAX_TASKS] = {0};
    for(int i = 0; i < numTasks; i++){
        int cycle = 0;
        for(int j = 0; j < numTasks; j++){
            if(!completedTasks[j] && dependenciesMet(completedTasks, j)){
                completedTasks[j] = 1;
                cycle = 1;
                break;
            }
        }
        if(!cycle){
            perror("Cycle in task dependency");
        }
    }
}

// Only main calls this function, after all four threads have finished.
// No candidate schedules are written to disk.
void writeSchedule(schedule_t idealSched){
    FILE *schedule = fopen("schedule.txt", "w");
    if(schedule == NULL){
        perror("Failed to open schedule file");
        exit(1);
    }
    fprintf(schedule, "Tasks scheduled: %d\n\n", idealSched.taskCount);
    for(int j = 0; j < idealSched.taskCount; j++){
        task_t *task = &tasks[idealSched.taskOrder[j]];
        fprintf(schedule, "%s:\n", task->taskName);
        fprintf(schedule, "Due Date: %s\n", task->dueDateInput);
        fprintf(schedule, "Due Time: %s\n", task->dueTimeInput);
        fprintf(schedule, "Estimated Time: %f\n", task->estTimeToComp);
        fprintf(schedule, "Time Spent: %f\n", task->timeSpent);
        fprintf(schedule, "Remaining Time: %f\n", task->timeRemaining);
        fprintf(schedule, "Dependent on: %s\n", task->dependentOnInput);
        fprintf(schedule, "Do Before: %s\n", task->doBeforeInput);
        if(task->completed){
            fprintf(schedule, "Completed: Yes\n\n");
        } else {
            fprintf(schedule, "Completed: No\n\n");
        }
    }
    double timeLeft = session - sessionElapsed;
    if(timeLeft < 0){
        timeLeft = 0; // Ignore tiny floating-point rounding errors.
    }
    fprintf(schedule, "Unused session time: %f hours\n\n", timeLeft);
    int error = ferror(schedule);

    fprintf(schedule, "These are the tasks you completed:\n");
    int completedCount = 0;
    double totalTimeSpent = 0;

    for(int i = 0; i < numTasks; i++){
        if(tasks[i].completed == 1){
            fprintf(schedule, "Task: %s\n", tasks[i].taskName);
            fprintf(schedule, "Time Spent: %f\n", tasks[i].timeSpent);

            totalTimeSpent += tasks[i].timeSpent;
            completedCount++;
        }
    }

    fprintf(schedule, "The total number of tasks completed: %d\n", completedCount);
    fprintf(schedule, "The total time spent: %f\n", totalTimeSpent);

    if(fclose(schedule) != 0 || error){
        perror("Failed writing schedule");
    }
}


// Times how long the task task took to complete and returns the time
// Looked at the man page for time.h to understand the time functions.
int timeTask(task_t *task, double timeLimit, schedule_t idealSched){
    time_t start;
    time_t end;
    double secondsPassed;
    double timePassed;
    char choice[MAX_LINE];

    while(sessionElapsed < session){
        //Ensures the timer does not go past the end of the session
        double secondsLeft = (session - sessionElapsed) * 3600.0;
        double waitTime = timeLimit;

        if(waitTime > secondsLeft){
            waitTime = secondsLeft;
        }

        printf("You are working on task: %s\n", task->taskName);
        printf("You have %f minutes to complete this task.\n", waitTime / 60.0);

        start = time(NULL);
        sleep(waitTime);
        end = time(NULL);

        secondsPassed = difftime(end, start);
        timePassed = secondsPassed / 3600.0; // stores the time in hours

        // Updates task and session time.
        task->timeSpent += timePassed;
        task->timeRemaining -= timePassed;
        sessionElapsed += timePassed;

        if(task->timeRemaining < 0){
            task->timeRemaining = 0;
        }
        printf("%f minutes have passed.\n ", secondsPassed / 60.0);
        printf("Total session time passed: %f\n", sessionElapsed * 60.0);
        printf("Time spent on %s: %f\n", task->taskName, sessionElapsed * 60.0);

        // Updates the schedule file
        writeSchedule(idealSched);

        if(sessionElapsed >= session){
            printf("Your session time window has ended!\n");
            return 1;
        }

        while(1){
            printf("Would you like to keep working on this task, mark the task as done, move to the next task, or quit?\n");
            printf("Type 'continue', 'done', 'next', or 'quit'.\n");
            // While loop checks if the user input is valid. If the input is not valid it will have the user re-enter their input.
            while(scanf("%s", choice) != 1 || (strcmp(choice, "continue") != 0 && strcmp(choice, "Continue") != 0 
            && strcmp(choice, "next") != 0 && strcmp(choice, "Next") != 0 && strcmp(choice, "quit") != 0 
            && strcmp(choice, "Quit") != 0 && strcmp(choice, "done") != 0 && strcmp(choice, "Done") != 0)){
                printf("Invalid input. Please type 'continue', 'next', or 'quit' .\n");
            }
            // If the user input they are done, it will print that the task is completed.
            if(strcmp(choice, "continue") == 0 || strcmp(choice, "Continue") == 0){
                printf("Continuing with task: %s\n", task->taskName);
                break;
            } else if(strcmp(choice, "next") == 0 || strcmp(choice, "Next") == 0){
                printf("Moving onto the next task\n");
                return 1;
            } else if(strcmp(choice, "quit") == 0 || strcmp(choice, "Quit") == 0){
                printf("Saving your schedule and exiting.\n");
                writeSchedule(idealSched);
                return 0;
            } else if (strcmp(choice, "done") == 0 || strcmp(choice, "Done") == 0){
                task->completed = 1;
                printf("You Completed task %s\n", task->taskName);
                return 1;
            }
        }
    }
    return 1;
}

void printCompletedTasks(){
    printf("These are the tasks you completed:\n");
    int completedCount = 0;
    double totalTimeSpent = 0;

    for(int i = 0; i < numTasks; i++){
        if(tasks[i].completed == 1){
            printf("Task: %s\n", tasks[i].taskName);
            printf("Time Spent: %f\n", tasks[i].timeSpent);

            totalTimeSpent += tasks[i].timeSpent;
            completedCount++;
        }
    }

    printf("The total number of tasks completed: %d\n", completedCount);
    printf("The total time spent: %f\n", totalTimeSpent);
}


int main(int argc, char **argv){

    if(argc != 3 && argc != 4){
        fprintf(stderr, "Usage: ./work-scheduler inputFile studySessionLength [numCheckIns]");
        return 1;
    }

    session = number(argv[2]);
    long checkIns = 1;
    if(argc == 4){
        char *end;
        checkIns = strtol(argv[3], &end, 10);
        if(end == argv[3] || *end != '\0' || checkIns <= 0){
            perror("Invalid number of check-ins");
        }
    }

    FILE *input;
    input = fopen(argv[1], "r");
    if(input == NULL){
        perror("Failed to open input file");
        return 1;
    }

    task_t workingTasks[MAX_TASKS] = {0};
    tasks = workingTasks;
    task_t task = {0};
    int result;
    while((result = read_task(input, &task)) != 0){
        if(result == -1){
            printf("failed to read task: %d!\n", numTasks);
            fclose(input);
            return 1;
        }
        if(result == 2){
            continue;
        }
        if(numTasks >= MAX_TASKS){
            printf("Too many tasks");
            fclose(input);
            return 1;
        }
        tasks[numTasks] = task;
        numTasks++;
    }

     if(numTasks == 0){
        printf("There are no tasks!\n");
        return 1;
    }

    fclose(input);
    setupDependencies();

    // split starting tasks among NUM_THREADS threads
    pthread_t threads[NUM_THREADS];
    threadArgs_t args[NUM_THREADS];
    for(int i = 0; i < NUM_THREADS; i++){
        args[i].tasks = tasks;
        args[i].start = i * numTasks / NUM_THREADS;
        args[i].end = (i + 1) * numTasks / NUM_THREADS;
        if(pthread_create(&threads[i], NULL, threadHelper, &args[i]) != 0){
            perror("Failed creating thread");
        }
    }
    // Wait for each thread and compare its best schedule with the others.
    schedule_t idealSched = {0};
    for(int i = 0; i < NUM_THREADS; i++){
        if(pthread_join(threads[i], NULL) != 0){
            perror("Failed joining thread");
        }
        if(better(args[i].idealSched, idealSched)){
            idealSched = args[i].idealSched;
        }
    }
    writeSchedule(idealSched);

    printf("Your schedule has %d task(s):\n", idealSched.taskCount);
    for(int i = 0; i < idealSched.taskCount; i++){
        int taskIndex = idealSched.taskOrder[i];
        printf("%d. %s\n", i + 1, tasks[taskIndex].taskName);
    }

    // Free memo after threads complete
    while(memo != NULL){
        memoEntry_t *next = memo->next;
        free(memo);
        memo = next;
    }
    pthread_mutex_destroy(&lock);

    double sessions = session * 3600.0 / checkIns;

    // Will time each task in the ideal schedule as the user completes them.
    for(int i = 0; i < idealSched.taskCount; i++){
        if(sessionElapsed >= session){
            printf("Your work session has ended.\n");
            break;
        }

        int taskIndex = idealSched.taskOrder[i];
        int result = timeTask(&tasks[taskIndex], sessions, idealSched);

        writeSchedule(idealSched);

        if(result == 0){
            printf("The program stopped. Your schedule has been saved.\n");
            break;
        }

        if(i == idealSched.taskCount - 1 && sessionElapsed < session){
            printf("You have no other tasks in your schedule");
            break;
        }
    }

    printCompletedTasks();

    return 0;
}

