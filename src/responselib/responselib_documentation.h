#pragma once

/*! \file 
	Contains \ref responselib "documentation for the Response Lib", aka "response rules 2.0"
	
 */


/*! \defgroup responselib ResponseLib
	Responselib is a general pattern-matching rules database. 
	It's used to select behavior based on a set of rules, where each rule 
	has a list of criteria that must be met for it to match, and a query
	consists of a bunch of facts about the world. Rule matches are scored
	based on how many criteria matched (eg, how specific the match was), 
	and may have optional criteria which increase the score of a matching
	rule. By sorting matches from highest to lowest score, you can get
	an intelligent database that does fuzzy pattern-matching.
	
	Responselib is based on the Response Rules dialog engine used in Source1.
	Although we use "response rules" to refer to the Source1 dialog engine as a whole, it's best thought of as four parts: 
	- The core pattern-matching engine, which effectively finds sorted rows in a database based on a fuzzy query
	- An input file that sets up the database ("responserules.txt")
	- Gameplay code which issues queries to the database (eg "response concepts") 
	- Actions which occur as a result of what's found in the database (eg AI speech)
	We want to maintain separation between these parts, both conceptually and programmatically, so that we can change one of them
	without upending the whole system. The previous Response Rules was so intimately tied up with the machinery of making sound
	come out of AIs and the gameplay code driving it that changing anything in the chain meant changing everything. But there's
	no reason to think of it as all one system: on the contrary, if we can make the pattern-matching engine freestanding, then it
	can drive many things other than AI speech, like environmental sound or behavior or even game logic.  So I'll address each of
	these parts in turn as individual subsystems, and in this mail I’ll address just the first two.

	The pattern matching engine (henceforth referred to as "the Rules engine") solves a similar problem to a range-search in
	computational geometry, but in reverse: given a database of n subspaces in a c-dimensional universe, and a q-dimensional
	point, enumerate all the subspaces in which that point lies. The important constraints it implies for everything touching it are:
	- Criteria are either boolean numeric comparisons (like = or >), or λ-functions (like " < ($globalfunc() + 2)").
		- All strings become 32 bit hashes, so equality to a string is really a numeric comparison.
	- Comparisons to numbers are faster than running functions on the fly.
	- Comparisons to static, compile-time numbers are faster than comparisons to runtime variables. 
	- So for users of the system, there's three kinds of comparison: 
		- static data (numbers known at load time), 
		- dynamic data (numbers loaded from runtime variables), and 
		- functions (arbitrary comparison code). 

	This also implies how the performance metrics will work: since the system will partition by the fastest criteria first,
	narrowing the search set before going on to the slower comparisons, the profiler can report "number of static criteria
	tested", "dynamic criteria tested", and "functions tested", very much like an SQL query optimizer. That'll make very
	clear when a query can be optimized by adding some static fields, or replacing an ad-hoc function with a static variable.

	The input format can be pretty much anything, and it's easy enough to change in the future; so for now I'd like to see 
	if we can actually use Squirrel for the input files like I had in my examples. That would save on having to write a new 
	parser, since we could effectively load the input files by simply executing the Squirrel, like JSON: running the file 
	sets up all the data structures. Iterative testing would be easy since the writers could just reload and run the .nut 
	file to get their new response rules into the engine; they wouldn't even have to restart the level. Moving to a compiled 
	data format would still be pretty easy, since we could run the Squirrel in an offline interpreter (during the build step), 
	then emit the parsed data structures into a compressed binary file that the Rules read directly. 


*/

/** \mainpage
	See \ref responselib "ResponseLib" for the overview, and \ref rr2 "the RR2 namespace" for
	interface classes.
*/