#include <pthread.h>
#include <stdlib.h>

#include "csesem.h"
#include "pcq.h"

/* This structure must contain everything you need for an instance of a
 * PCQueue.  The given definition is ABSOLUTELY NOT COMPLETE.  You will
 * have to add several items to this structure. */
struct PCQueue {
    int slots;
    void **queue;
    // need a head/tail, flags for destroyed queues, counter of active threads
    int head;
    int tail;
    int destroyed;
    int active;
    int count;
    
    // for the threads one protector and three conditions
    pthread_mutex_t lock;
    pthread_cond_t check_empty;
    pthread_cond_t empty;
    pthread_cond_t check_full;
};
// helper to rewrite a clear process for failed attempts because there are so much ifs and its too long
static void clean(PCQueue pcq)
{
    if (pcq == NULL) return;
    if (pcq->queue != NULL) free(pcq->queue);
    free(pcq);
}
/* The given implementation performs no error checking and simply
 * allocates the queue itself.  You will have to create and initialize
 * (appropriately) semaphores, mutexes, condition variables, flags,
 * etc. in this function. */
PCQueue pcq_create(int slots) {
    // check if slots is empty
    if (slots <= 0) return NULL;
    PCQueue pcq = calloc(1, sizeof(*pcq));
    // check if build failed
    if (pcq == NULL) return NULL;
    pcq->queue = calloc(slots, sizeof(void *));
    if (pcq->queue == NULL)
        {
            free(pcq);
            return NULL;
        }
    // now initialize the ints
    pcq->slots = slots;
    pcq->head = 0;
    pcq->tail = 0;
    pcq->destroyed = 0;
    pcq->active = 0;
    pcq->count = 0;
    // intialize the threads
    if (pthread_mutex_init(&pcq->lock, NULL) != 0)
        {
            clean(pcq);
            return NULL;
        }
    if (pthread_cond_init(&pcq->check_empty, NULL) != 0)
        {
            pthread_mutex_destroy(&pcq->lock);
            clean(pcq);
            return NULL;
        }
    if (pthread_cond_init(&pcq->empty, NULL) != 0)
        {
            pthread_cond_destroy(&pcq->check_empty);
            pthread_mutex_destroy(&pcq->lock);
            clean(pcq);
            return NULL;
        }
    if (pthread_cond_init(&pcq->check_full, NULL) != 0)
        {
            pthread_cond_destroy(&pcq->check_empty);
            pthread_cond_destroy(&pcq->empty);
            pthread_mutex_destroy(&pcq->lock);
            clean(pcq);
            return NULL;
        }

    return pcq;
}

/* This implementation does nothing, as there is not enough information
 * in the given struct PCQueue to even usefully insert a pointer into
 * the data structure. */
void pcq_insert(PCQueue pcq, void *data)
{
    // insert data into queue
    // if there is space, insert and return fast
    // if full, block till there is space
    // if queue is destroyed then return without insert
    // check if null first
    if (pcq == NULL) return;
    // start by locking mutex variable
    pthread_mutex_lock(&pcq->lock);
    // increment active to let it know that it is ready
    pcq->active++;
    // while loop to check if queue is destroyed and count is equal to slots
    while (!pcq->destroyed && pcq->count == pcq->slots)
        {
            // update condition variable with wait to atomically release and block
            pthread_cond_wait(&pcq->check_full, &pcq->lock);
        }
    // since everything fter the while loop means the queue is not full
    // or queue is being destroyed so now while it is destroyed
    if (pcq->destroyed)
        {
            // while its being destroyed decrement active variable
            pcq->active--;
            // check if destroyed and active is set baack to 0
            if (pcq->destroyed && pcq->active == 0)
                {
                    // set the condition signal to empty variabel
                    pthread_cond_signal(&pcq->empty);
                }
            // unlock and return, forgot to do it here so prob failed here
            pthread_mutex_unlock(&pcq->lock);
            return;
        }
    // now preoved that it isnt being destroyed, now this means there is space
    // should insert at tail then circular advance from tail++ % num of slots
    pcq->queue[pcq->tail] = data;// insert the data finally after checking all cases
    // increment tail position
    pcq->tail = (pcq->tail + 1) % pcq->slots;
    // increment the count
    pcq->count++;
    // set condition signal to wake up one
    pthread_cond_signal(&pcq->check_empty);
    // decrement the active vari
    pcq->active--;
    // check if destroying is in progress
    if (pcq->destroyed && pcq->active == 0)
        {
            // if being destroyed and active is empty
            // set condition variable empty so it can finish
            pthread_cond_signal(&pcq->empty);
        }
    // finallu unlock to release so others can use queue
    pthread_mutex_unlock(&pcq->lock);
}

/* this implementation does nothing, for the same reason as
 * pcq_insert(). */
void *pcq_retrieve(PCQueue pcq)
{
    // check if queue null
    if (pcq == NULL) return NULL;// need to return NULL cant leave it empty
    // start by locking a thread while modifying/looking through the queue
    pthread_mutex_lock(&pcq->lock);
    // set active variable to 1/increment it to let it now that it is being used
    pcq->active++;
    // while loop until destoryed and count is eq to 0
    while (!pcq->destroyed && pcq->count == 0)
        {
            // set condition wait to check empty at the locked mutex
            pthread_cond_wait(&pcq->check_empty, &pcq->lock);
        }
    // after waking, check destroyed case
    if (pcq->destroyed && pcq->count == 0)
        {
            // decrement active to let know we are done
            pcq->active--;
            // check if destroyed is in progres and active is done
            if (pcq->destroyed && pcq->active == 0)
                {
                    // set condition signal to empty
                    pthread_cond_signal(&pcq->empty);
                }
            // unlock before return nothing/null
            pthread_mutex_unlock(&pcq->lock);
            return NULL;
        }
    // now base cases are over with and start looking through the queue for the actual item
    void *output = pcq->queue[pcq->head];// at least one item
    // traverse head with same algorithm in insert and decrement count
    pcq->head = (pcq->head + 1) % pcq->slots;
    // decrement count
    pcq->count--;
    // set condition signal to check if full variable
    pthread_cond_signal(&pcq->check_full);
    // decrement active to let know we done
    pcq->active--;
    // check if in progress of destorying
    if (pcq->destroyed && pcq->active == 0)
        {
            pthread_cond_signal(&pcq->empty);// make sure everything is empty
        }
    // unlock and return the output taken earlier
    pthread_mutex_unlock(&pcq->lock);
    return output;
}

/* The given implementation blindly frees the queue.  A minimal
 * implementation of this will need to work harder, and ensure that any
 * synchronization primitives allocated here are destroyed; a complete
 * and correct implementation will have to synchronize with any threads
 * blocked in pcq_insert() or pcq_retrieve().
 *
 * You should implement the complete and correct clean teardown LAST.
 * Make sure your other operations work, first, as they will be tightly
 * intertwined with teardown and you don't want to be debugging it all
 * at once!
 */
void pcq_destroy(PCQueue pcq)
{
    // lock and set destroyed flag to 1, wake threads, dont destroy while theyre being used tho
    // wait for them then destroy them
    // use the broadcasting func
    // check if queue already empty/null
    if (pcq == NULL) return;
    // lock in place thread
    pthread_mutex_lock(&pcq->lock);
    // set flag of destroyed to 1 to treu for whenever they check if its being destroyed
    pcq->destroyed = 1;
    // using broadcsat func, it wakes up the threads so they check the destroyed variable
    pthread_cond_broadcast(&pcq->check_empty);
    pthread_cond_broadcast(&pcq->check_full);// for both conditions
    // now going back to earlier, wait until rest of empoty is done being used
    while (pcq->active > 0)
        {
            // wait until they are done being used
            pthread_cond_wait(&pcq->empty, &pcq->lock);
        }
    // unlock thread and then destroy the remaining variablees
    pthread_mutex_unlock(&pcq->lock);
    // destroy all primitives
    pthread_mutex_destroy(&pcq->lock);
    pthread_cond_destroy(&pcq->empty);
    pthread_cond_destroy(&pcq->check_empty);
    pthread_cond_destroy(&pcq->check_full);
    free(pcq->queue);
    free(pcq);
}