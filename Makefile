CC := clang
CFLAGS := -g -Wall -Werror -Wno-unused-function -Wno-unused-variable

all: work-scheduler

clean:
	rm -f work-scheduler

work-scheduler: main.c work-scheduler.c util.c work-scheduler.h util.h
	$(CC) $(CFLAGS) -o work-scheduler main.c work-scheduler.c util.c -lpthread

zip:
	@echo "Generating work-scheduler.zip file to submit to Gradescope..."
	@zip -q -r work-scheduler.zip . -x .git/\* .vscode/\* .clang-format .gitignore work-scheduler
	@echo "Done. Please upload work-scheduler.zip to Gradescope."