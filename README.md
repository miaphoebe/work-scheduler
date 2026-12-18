# work-scheduler
Authors: Mia Hoffmann Kamrat and Breanna Sanders
# how to run
compile using `make`
run `./work-scheduler <inputFileName> <studySessionLen> [<numCheckIns>]`
inputFileName must be a .txt file
studySessionLen must be a double greater than or equal to 1
numCheckIns must be an integer number, but is optional

# input file format
the file should contain a list of tasks with the following format for each task on each line:
`taskName;dueDate;dueTime;sessionLength;dependentOn;doBefore`
Tasks should be separated only by a newline character.

Information for a single task is semicolon separated.
Each field has the following requirements: 
taskName: must not be empty and must contain only letters, numbers, and spaces
dueDate: format is MM/DD/YYYY. Invalid dates can cause unexpected behavior.
dueTime: format is HH:MM. Invalid times can cause unexpected behavior.
sessionLength: must be a double greater than or equal to 1
dependentOn: optional, must be the same format as taskName if not blank (should be used to indicate tasks that the given task should only be done after the dependencies are completed)
doBefore: optional, must be the same format as taskName if not blank (should be used to indicate tasks that should be only completed after the given task)

If these requirements are not met, the program's behavior is unknown. 

# example usage
Input file input1.txt: 
task1;12/01/2026;23:59;1;;
task2;12/15/2026;13:59;1;task4;
task3;12/10/2026;23:59;1;task2;task5
task4;12/10/2026;13:59;1;;task2
task5;12/11/2026;23:59;1;;

Run: `./work-scheduler input1.txt 2 4`

Prints in terminal: 
Your schedule has 2 task(s):
1. task1
2. task4
You are working on task: task1
You have 30.000000 minutes to complete this task.

Updates/creates schedule.txt file to include the schedule and current session information: 
Tasks scheduled: 2

task1:
Due Date: 12/01/2026
Due Time: 23:59
Estimated Time: 1.000000
Time Spent: 0.000000
Remaining Time: 1.000000
Dependent on: 
Do Before: 
Completed: Yes

task4:
Due Date: 12/10/2026
Due Time: 13:59
Estimated Time: 1.000000
Time Spent: 0.000000
Remaining Time: 1.000000
Dependent on: 
Do Before: task2
Completed: Yes

Unused session time: 2.000000 hours

These are the tasks you completed:
Task: task1
Time Spent: 0.000000
Task: task4
Time Spent: 0.000000

After 30 minutes, it prompts the user:
30.000000 minutes have passed.
 Total session time passed: 30.000000
Time spent on task1: 30.000000
The schedule.txt file has been updated.

Would you like to keep working on this task, mark the task as done, move to the next task, or quit?
Type 'continue', 'done', 'next', or 'quit'.

If the user types continue, it will continue on that task until the next check-in. No completed tasks will be added. If the user types done, it will mark task1 as completed, add it to completed_tasks.txt, and switch to task4. If the user types next, it will switch to task4 without marking task1 as completed. If the user quits, it exits the program. 

Quit prompts the same sort of output as when the session is over:
Saving your schedule and exiting.
The program stopped. Your schedule has been saved.

Tasks completed this session:
task1: 0.000000 hours
task4: 0.000000 hours
Total completed: 0

Expected output for completed_tasks.txt if a task is completed:
task1;12/17/2026;12:00;0.000277778;;;0.000277778
task4;12/17/2026;12:00;0.000277778;;task2;0.000277778

Format: taskName;dateCompleted:timeCompleted:timeTookToComplete;dependentOnInput;doBeforeInput

schedule.txt is updated as the user interacts. example ending file state:
Tasks scheduled: 2

task1:
Due Date: 12/01/2026
Due Time: 23:59
Estimated Time: 1.000000
Time Spent: 0.000278
Remaining Time: 0.000000
Dependent on: 
Do Before: 
Completed: Yes

task4:
Due Date: 12/10/2026
Due Time: 13:59
Estimated Time: 1.000000
Time Spent: 0.000278
Remaining Time: 0.000000
Dependent on: 
Do Before: task2
Completed: Yes

Unused session time: 1.999444 hours

These are the tasks you completed:
Task: task1
Time Spent: 0.000278
Task: task4
Time Spent: 0.000278