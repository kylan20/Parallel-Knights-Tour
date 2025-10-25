#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <string.h>
#include <sys/types.h>
#include <sys/resource.h>
#include <sys/wait.h>

int child_process(int m, int n, int currentRow, int currentCol, int count, int **board, int *pipefd);
int block_on_waitpid( pid_t pid );
int is_int(char *num);
int validPos(int m, int n, int r, int c, int **board);
void getLocation(int i, int *r, int *c);

int main(int argc, char **argv) {
	//Disables buffering
	setvbuf( stdout, NULL, _IONBF, 0 );

	//Ensure arguments are correct
	if(argc != 5) {
		perror("ERROR: Incorrect argument(s)\nUSAGE: ./hw2.out <m> <n> <r> <c>");
		return EXIT_FAILURE;
	}

	if( !is_int(*(argv + 1)) || !is_int(*(argv + 2)) || !is_int(*(argv + 3)) || !is_int(*(argv + 4)) ) {
		perror("ERROR: Incorrect argument(s)\nUSAGE: ./hw2.out <m> <n> <r> <c>");
		return EXIT_FAILURE;
	}

	//Ensure starting point is in range
	int m = atoi(*(argv + 1));
	int n = atoi(*(argv + 2));
	int r = atoi(*(argv + 3));
	int c = atoi(*(argv + 4));
	int stop = 1;
	if( m > 0 && n > 0 ) {
		if( r < m && c < n ) {
			stop = 0;
		}
	}
	if(stop) {
		perror("ERROR: Incorrect argument(s)\nUSAGE: ./hw2.out <m> <n> <r> <c>");
		return EXIT_FAILURE;
	}

	//Cap fork max (36 allows one fork, 37 allows 2....)
	/*
	struct rlimit rl;
	getrlimit(RLIMIT_NPROC, &rl);
	rl.rlim_cur = 750;
	if (setrlimit(RLIMIT_NPROC, &rl) != 0) {
	    perror("ERROR: setrlimit failed");
	    return EXIT_FAILURE;
	}
	*/

	//Done argument errors ----------------------------------------------------------------------- //


	//Creating the pipe
	int *pipefd = calloc(2, sizeof(int));
	int rc = pipe(pipefd);
	if(rc == -1) {
		perror("ERROR: pipe() failed");
		return EXIT_FAILURE;
	}
	//Counts number of closed and open paths found
	int closedCount = 0;
	int openCount = 0;

	//pipefd[0] <==> read end
	//pipefd[1] <==> write end

	//Creating the board
	int **board = calloc(m, sizeof(int *));
	for(int row = 0; row < m; row++) {
		*(board + row) = calloc(n, sizeof(int));
	}

	//Bool for the continuation of the loop
	int valid = 1;
	//Keeps track of potential paths found
	int paths = 0;
	//Current location
	int cRow = r;
	int cCol = c;
	//Mark starting position to -1 (identifying feature)
	*(*(board + r) + c) = -1;
	//Counts number of steps made
	int count = 1;
	//Holds first found valid location
	int firstValidRow;
	int firstValidCol;
	//Holds children count
	int children = 0;

	//First messages
#ifdef NO_PARALLEL
	printf("P%d: Solving the knight's tour problem for %dx%d board %cNO_PARALLEL%c\n", getpid(), m, n, 91, 93);
#else
	printf("P%d: Solving the knight's tour problem for %dx%d board\n", getpid(), m, n);
#endif
	printf("P%d: Starting at row %d and column %d (move #1)\n", getpid(), r, c);

	//For storing potential moves
	int *foundRows = calloc(8, sizeof(int));
	int *foundCols = calloc(8, sizeof(int));

	//Starting loop
	while(valid) {
		valid = 0;
		paths = 0;
		for(int i = 0; i < 8; i++) {
			//Reset potential moves
			*(foundRows + i) = 0;
			*(foundCols + i) = 0;

			int nROffset;
			int nCOffset;
			//Gets next location to check
			getLocation(i, &nROffset, &nCOffset);
			//Ensures its valid
			if(validPos(m, n, cRow + nROffset, cCol + nCOffset, board) != 1) {
				continue;
			}
			//Atleast one path is found (not a dead end)
			valid = 1;

			//Update paths, board, and current row/col
			paths++;
			int newRow = cRow + nROffset;
			int newCol = cCol + nCOffset;

			//Save first valid location found for after potential forks are created
			if(paths == 1) {
				firstValidRow = newRow;
				firstValidCol = newCol;
				*(foundRows) = newRow;
				*(foundCols) = newCol;
			}
			else { //Another path found; creating child process
				*(foundRows + paths - 1) = newRow;
				*(foundCols + paths - 1) = newCol;
			}

		} //End of for loop


		//Continuing the original path
		if(paths == 1) {
			cRow = firstValidRow;
			cCol = firstValidCol;
			if( *(*(board + cRow) + cCol) == 0) { //Mark spot as visited
				count++;
				*(*(board + cRow) + cCol) = 1;
			}

		}
		else if(paths > 1) { //Multiple paths found, forking now
#ifndef QUIET
			printf("P%d: %d possible moves after move #%d; creating %d child processes...\n", getpid(), paths, count, paths);
#endif
			break;
		}
		else { //No paths were found, finish searching
			valid = 0;
		}


	} //End of while loop
/*

	//Closed path potential
	if(count == (m*n) && validPos(m, n, firstValidRow, firstValidCol, board) == -1) {
		closedCount++;
		printf("P%d: Found a CLOSED knight's tour; notifying top-level parent process\n", getpid());
	}
	else if(count == (m*n)) {
		openCount++;
		printf("P%d: Found an OPEN knight's tour; notifying top-level parent process\n", getpid());
	}
#ifndef QUIET
	//Dead end
	else {

		printf("P%d: Dead end at move #%d\n", getpid(), count);
	}
#endif
*/

////////////////////////////////////////////////////////////
int maxCoverage = count;
for(int i = 0; i < paths; i++) {
	children++;
	pid_t childPid = fork(); 
	if(childPid == -1) {
		perror("ERROR: fork() failed");
		return EXIT_FAILURE;
	}
	int tempRow = *(foundRows + i);
	int tempCol = *(foundCols + i);
	//CHILD PROCESS
	if(childPid == 0) {
		int cov = child_process(m, n, tempRow, tempCol, count + 1, board, pipefd);
		for(int j = 0; j < m; j++) {
			free(*(board + j));
		}
		free(board);
		free(foundRows);
		free(foundCols);
		close(*(pipefd + 1));
		free(pipefd);
		return cov;
	}



#ifdef NO_PARALLEL												//NOT PARALLEL
	int coverage = block_on_waitpid(childPid);
	if(coverage > maxCoverage) {
		maxCoverage = coverage;
	}
}
#else
////////////////////////////////////////////////////////////	PARALLEL
}
	while(children > 0) {
		int temp;
		temp = block_on_waitpid(-1);
		children--;
		//Keep track of max coverage returned
		if(temp > maxCoverage) maxCoverage = temp;
	}


#endif

	//Close write end
	close(*(pipefd + 1));
	//Read from pipe
	char buffer;
	int bytesRead = read(*pipefd, &buffer, 1);
	while(bytesRead > 0) {
		if(buffer == 'o') {
			openCount++;
		}
		else if(buffer == 'c') {
			closedCount++;
		}
		bytesRead = read(*pipefd, &buffer, 1);
	}
	close(*pipefd);
	if(openCount == 0 && closedCount == 0) {
		printf("P%d: Search complete; partial solution(s) visited %d out of %d squares\n", getpid(), maxCoverage, (m * n));
	}
	else {
		printf("P%d: Search complete; found %d open tours and %d closed tours\n", getpid(), openCount, closedCount);
	}
	
	for(int i = 0; i < m; i++) {
		free(*(board + i));
	}
	free(board);
	free(foundRows);
	free(foundCols);
	free(pipefd);

} //End of main






int child_process(int m, int n, int currentRow, int currentCol, int givenCount, int **board, int *pipefd) {
	
	//Bool for the continuation of the loop
	int valid = 1;
	//Keeps track of potential paths found
	int paths = 0;
	//Current location
	int cRow = currentRow;
	int cCol = currentCol;
	//Counts number of steps made
	int count = givenCount;
	//Holds first found valid location
	int firstValidRow;
	int firstValidCol;
	//Holds children count
	int children = 0;

	//Mark current position as visited
	*(*(board + cRow) + cCol) = 1;

	//For storing potential moves
	int *foundRows = calloc(8, sizeof(int));
	int *foundCols = calloc(8, sizeof(int));

	//Starting loop
	while(valid) {

		valid = 0;
		paths = 0;
		for(int i = 0; i < 8; i++) {
			//Reset potential moves
			*(foundRows + i) = 0;
			*(foundCols + i) = 0;

			int nROffset;
			int nCOffset;
			//Gets next location to check
			getLocation(i, &nROffset, &nCOffset);
			//Ensures its valid
			if(validPos(m, n, cRow + nROffset, cCol + nCOffset, board) != 1) {
				continue;
			}
			//Atleast one path is found (not a dead end)
			valid = 1;

			//Update paths, board, and current row/col
			paths++;
			int newRow = cRow + nROffset;
			int newCol = cCol + nCOffset;

			//Save first valid location found for after potential forks are created
			if(paths == 1) {
				firstValidRow = newRow;
				firstValidCol = newCol;
				*(foundRows) = newRow;
				*(foundCols) = newCol;
			}
			else { //Another path found; creating child process
				*(foundRows + paths - 1) = newRow;
				*(foundCols + paths - 1) = newCol;
			}

		} //End of for loop


		//Continuing the original path
		if(paths == 1) {
			cRow = firstValidRow;
			cCol = firstValidCol;
			if( *(*(board + cRow) + cCol) == 0) { //Mark spot as visited
				count++;
				*(*(board + cRow) + cCol) = 1;
			}

		}
		else if(paths > 1) { //Multiple paths found, forking now
#ifndef QUIET
			printf("P%d: %d possible moves after move #%d; creating %d child processes...\n", getpid(), paths, count, paths);
#endif
			break;
		}
		else { //No paths were found, finish searching
			valid = 0;
		}


	} //End of while loop


	//Closed path potential
	if(count == (m*n) && validPos(m, n, firstValidRow, firstValidCol, board) == -1) {
		int bytesWritten = write(*(pipefd + 1), "c", 1);
		if(bytesWritten == -1) {
			perror("ERROR: write() failed");
			return EXIT_FAILURE;
		}
		printf("P%d: Found a CLOSED knight's tour; notifying top-level parent process\n", getpid());
	}
	//Open path
	else if(count == (m*n)) {
		int bytesWritten = write(*(pipefd + 1), "o", 1);
		if(bytesWritten == -1) {
			perror("ERROR: write() failed");
			return EXIT_FAILURE;
		}
		printf("P%d: Found an OPEN knight's tour; notifying top-level parent process\n", getpid());
	}
#ifndef QUIET
	//Dead end
	else {
		if(paths == 0)
			printf("P%d: Dead end at move #%d\n", getpid(), count);
	}
#endif


////////////////////////////////////////////////////////////
int maxCoverage = count;
for(int i = 0; i < paths; i++) {
	children++;
	pid_t childPid = fork(); 
	if(childPid == -1) {
		perror("ERROR: fork() failed");
		return EXIT_FAILURE;
	}
	int tempRow = *(foundRows + i);
	int tempCol = *(foundCols + i);
	//CHILD PROCESS
	if(childPid == 0) {
		int cov = child_process(m, n, tempRow, tempCol, count + 1, board, pipefd);

		free(foundRows);
		free(foundCols);

		close(*(pipefd + 1));
		close(*pipefd);

		return cov;
	}



#ifdef NO_PARALLEL												//NOT PARALLEL
	int coverage = block_on_waitpid(childPid);
	if(coverage > maxCoverage) {
		maxCoverage = coverage;
	}
}
#else
////////////////////////////////////////////////////////////	PARALLEL
}
	while(children > 0) {
		int temp;
		temp = block_on_waitpid(-1);
		children--;
		//Keep track of max coverage returned
		if(temp > maxCoverage) maxCoverage = temp;
	}


#endif





	/////////////////////////////



	close(*(pipefd + 1));
	close(*pipefd);
	
	free(foundRows);
	free(foundCols);

	return maxCoverage;
}








int block_on_waitpid( pid_t pid ) {
	int status;
	pid_t child_pid = waitpid(pid, &status, 0);
	if(WIFSIGNALED(status)) {
		printf("%d Killed by signal\n", child_pid);
		return 0;
	}

	//Gets the returned coverage number
	int maxCoverage = WEXITSTATUS(status);
	return maxCoverage;
}

//Returns if a string is a number
int is_int(char *num) {
	if(*num == '\0') return 0;
	while(*num) {
		if(!isdigit(*num)) return 0;
		num++;
	}
	return 1;
}

//Returns true if the spot given is valid
int validPos(int m, int n, int r, int c, int **board) {
	if(r < 0 || r >= m || c < 0 || c >= n) {
		return 0; //Not valid
	}
	else if( *( *( board + r ) + c) ) { //Spot has been visited
		return 0; //Not valid
	}
	else if( *( *( board + r ) + c) == -1) {
		return -1; //Starting point reached
	}
	else {
		return 1; //Valid
	}
}

//Returns the location offset to check based off of loop index
/*
		Start with (r-1) (c+2) 0
		//Bottom half
		(r+1) (c+2) 1
		(r+2) (c+1) 2
		(r+2) (c-1) 3
		(r+1) (c-2) 4
		//Rest of top half
		(r-1) (c-2) 5
		(r-2) (c-1) 6
		(r-2) (c+1) 7
	*/
void getLocation(int i, int *r, int *c) {
	switch(i) {
	case 0:
		*r = -1;
		*c = 2;
		break;
	case 1:
		*r = 1;
		*c = 2;
		break;
	case 2:
		*r = 2;
		*c = 1;
		break;
	case 3:
		*r = 2;
		*c = -1;
		break;
	case 4:
		*r = 1;
		*c = -2;
		break;
	case 5:
		*r = -1;
		*c = -2;
		break;
	case 6:
		*r = -2;
		*c = -1;
		break;
	case 7:
		*r = -2;
		*c = 1;
		break;
	}
}