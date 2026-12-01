# Project-5 Write Up

# Results:
The results of this project is to output the suppliers and how many pouches they all have, what enthusiasts get what pouches and how many they get.

# Questions:
• For this specific problem, what is a semaphore’s role in synchronization between supplier and tea
enthusiast threads?

The semaphores role in synchronization is that it coordinates blocking and signaling between suppliers and tea enthusiasts without waiting. 

• Tea enthusiasts access ingredients randomly, which may cause cyclic dependency? How did you ensure
there is no deadlock?

Deadlock is prevented by breaking the circular wait and hold and wait conditions required for deadlock. 
