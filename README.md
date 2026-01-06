# Thread-Safe Semaphore + Producer–Consumer Queue (C / pthreads)

This project implements:
- A counting semaphore (`csesem_*`) using pthread mutex + condition variable
- A bounded producer-consumer queue (`pcq_*`) supporting blocking insert/retrieve and safe teardown

## Build
```bash
make