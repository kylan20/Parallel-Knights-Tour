***- The Knight's Tour problem -***

A knight's tour is a sequence of legal knight moves that visits every square on the board **exactly once**.



*Open Tour -* The knight ends on a square that is **not** one knight move away from the start. In other words, you can't return back to the start.



*Closed Tour -* The knight ends one move away from the start meaning you can "*close the loop"*. These are more rare, especially on smaller boards.



**\*\* TO RUN \*\***

./knights\_tour <rows> <cols> <starting\_row> <starting\_col>



The first 2 parameters, rows and cols, determines the size of the board.

The last 2 parameters determine the starting position of the Knight on the board.



**\*\* EXAMPLE \*\***

./knights\_tour 5 5 2 3

