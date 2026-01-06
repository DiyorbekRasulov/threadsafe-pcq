#include <pthread.h>
#include <stdlib.h>

#include "csesem.h"

/* This definition of struct CSE_Semaphore is only available _inside_
 * your semaphore implementation.  This prevents calling code from
 * inadvertently invalidating the internal representation of your
 * semaphore.  See csesem.h for more information.
 *
 * You may place any data you require in this structure. */
struct CSE_Semaphore
{
    int count;// value of semaphore, greater than or eq to 0, same as input count
    pthread_mutex_t lock;// need for check
    pthread_cond_t condition;// wait/post/block/wake
};

/* This function must both allocate space for the semaphore and perform
 * any initialization that is required for safe operation on the
 * semaphore.  The user should be able to immediately call csesem_post()
 * or csesem_wait() after this routine returns. */
// requires a basic initialization process
CSE_Semaphore csesem_create(int count) {
    // start off by checking to see if count is less than 0 if so return null
    if (count < 0) return NULL;
    CSE_Semaphore sem = calloc(1, sizeof(struct CSE_Semaphore));
    // check if sem failed
    if (sem == NULL) return NULL;
    // set the count to structs count
    sem->count = count;
    // init the lock variable in sem to default
    if (pthread_mutex_init(&sem->lock, NULL) != 0)
        {
            // if not eq to 0 then free and return NULL
            free(sem);
            return NULL;
        }
    // init the condition variable in sem to default
    if (pthread_cond_init(&sem->condition, NULL) != 0)
        {
            // if it didnt initialize properly, destroy for condition vars
            pthread_mutex_destroy(&sem->lock);
            free(sem);
            return NULL;
        }
    return sem;
}

void csesem_post(CSE_Semaphore sem)
{
    // check if input is null, if so return
    if (sem == NULL) return;
    // lock sem at lock
    pthread_mutex_lock(&sem->lock);// crit section
    // increment counter variable in sem
    sem->count++;
    // now wake up one thread from csesem_wait, if exists, one release one wait
    pthread_cond_signal(&sem->condition);
    // finally leave the crit section
    pthread_mutex_unlock(&sem->lock);// by unlocking? test again here
}

void csesem_wait(CSE_Semaphore sem)
{
    // check if input is null, if so return
    if (sem == NULL) return;
    // lock sem at lock so i could look into count
    pthread_mutex_lock(&sem->lock);// safely look now
    // while loop while count is 0 until another thread posts
    // used for race condition tests too
    while (sem->count == 0)
        {
            // atomic lock release, atomic is when it all happens at once
            pthread_cond_wait(&sem->condition, &sem->lock);
        }
    // decrement count from sem
    sem->count--;
    // exit crit section finally
    pthread_mutex_unlock(&sem->lock);
}

/* This function should destroy any resources allocated for this
 * semaphore; this includes mutexes or condition variables. */
void csesem_destroy(CSE_Semaphore sem)
{
    // check if input is empty
    if (sem == NULL) return;
    // to destroy use mutex destroy and conditiona destroy then free
    pthread_mutex_destroy(&sem->lock);
    pthread_cond_destroy(&sem->condition);
    free(sem);
}