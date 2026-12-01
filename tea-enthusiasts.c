#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>
#include <stdbool.h>
#include <errno.h>
#include <string.h>

/* Thread counts per Specification */
#define NUM_SUPPLIERS 9
#define NUM_ENTHUSIASTS 18

/* Ingredient indices (3 Tea Leaves + 6 Other Ingredients = 9 Suppliers) */
#define NUM_TEA_LEAVES 3
#define NUM_OTHER_INGREDIENTS 6

const char *INGREDIENT_NAMES[NUM_SUPPLIERS] = {
    "White Tea Leaf",
    "Green Tea Leaf",
    "Oolong",
    "Chamomile",
    "Peppermint Oil",
    "Hibiscus",
    "Puffed Rice",
    "Spice",
    "Dried Berries"
};

/* Global shared state */
int pouches[NUM_SUPPLIERS];
int waiting_enthusiasts[NUM_SUPPLIERS];
bool program_done = false;

/* Synchronization primitives */
pthread_mutex_t table_mutex;
sem_t supplier_wake_sem[NUM_SUPPLIERS];
sem_t ingredient_avail_sem[NUM_SUPPLIERS];

/* Thread argument structures */
typedef struct {
    int id;
    int batch_size;
} SupplierArgs;

typedef struct {
    int id;
    int num_recipes;
} EnthusiastArgs;

/* Helper to safely shuffle an array of indices for unique random selection */
void shuffle_indices(int *array, int n, unsigned int *seed) {
    for (int i = n - 1; i > 0; i--) {
        int j = rand_r(seed) % (i + 1);
        int temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

/* Supplier thread routine */
void *supplier_routine(void *arg) {
    SupplierArgs *s_args = (SupplierArgs *)arg;
    int id = s_args->id;
    int batch_size = s_args->batch_size;
    free(s_args);

    while (1) {
        /* Wait until woken up by an enthusiast (or main at termination) */
        sem_wait(&supplier_wake_sem[id]);

        pthread_mutex_lock(&table_mutex);

        /* Check if all enthusiasts have terminated */
        if (program_done) {
            pthread_mutex_unlock(&table_mutex);
            break;
        }

        /* Only restock if pouches are currently 0 */
        if (pouches[id] == 0) {
            pouches[id] += batch_size;
            printf("\033[0;31mSupplier %d (%s) added %d pouches to the table (Total: %d).\033[0m\n",
                   id + 1, INGREDIENT_NAMES[id], batch_size, pouches[id]);
            fflush(stdout);

            /* Inform any waiting enthusiast threads that pouches were added */
            int to_wake = waiting_enthusiasts[id];
            for (int i = 0; i < to_wake; i++) {
                sem_post(&ingredient_avail_sem[id]);
            }
        }

        pthread_mutex_unlock(&table_mutex);
    }

    return NULL;
}

/* Tea Enthusiast thread routine */
void *enthusiast_routine(void *arg) {
    EnthusiastArgs *e_args = (EnthusiastArgs *)arg;
    int id = e_args->id;
    int num_recipes = e_args->num_recipes;
    free(e_args);

    unsigned int seed = (unsigned int)(time(NULL) ^ (id * 7919));

    for (int r = 1; r <= num_recipes; r++) {
        bool selected[NUM_SUPPLIERS] = {false};

        /* Select 1 to 2 varieties of tea leaf */
        int tea_count = (rand_r(&seed) % 2) + 1;
        int tea_indices[NUM_TEA_LEAVES] = {0, 1, 2};
        shuffle_indices(tea_indices, NUM_TEA_LEAVES, &seed);
        for (int i = 0; i < tea_count; i++) {
            selected[tea_indices[i]] = true;
        }

        /* Select 1 to 4 other ingredients */
        int other_count = (rand_r(&seed) % 4) + 1;
        int other_indices[NUM_OTHER_INGREDIENTS] = {3, 4, 5, 6, 7, 8};
        shuffle_indices(other_indices, NUM_OTHER_INGREDIENTS, &seed);
        for (int i = 0; i < other_count; i++) {
            selected[other_indices[i]] = true;
        }

        /* Build recipe string and display selected recipe */
        char recipe_str[256] = "";
        bool first = true;
        for (int i = 0; i < NUM_SUPPLIERS; i++) {
            if (selected[i]) {
                if (!first) {
                    snprintf(recipe_str + strlen(recipe_str),
                             sizeof(recipe_str) - strlen(recipe_str), ", ");
                }
                snprintf(recipe_str + strlen(recipe_str),
                         sizeof(recipe_str) - strlen(recipe_str), "%s", INGREDIENT_NAMES[i]);
                first = false;
            }
        }

        pthread_mutex_lock(&table_mutex);
        printf("\033[0;92mEnthusiast %d (Recipe %d/%d) selected: %s\033[0m\n",
               id + 1, r, num_recipes, recipe_str);
        fflush(stdout);
        pthread_mutex_unlock(&table_mutex);

        /* Procure each required ingredient */
        for (int i = 0; i < NUM_SUPPLIERS; i++) {
            if (!selected[i]) {
                continue;
            }

            pthread_mutex_lock(&table_mutex);
            while (pouches[i] == 0) {
                /* Ingredient unavailable: wake supplier and wait */
                waiting_enthusiasts[i]++;
                sem_post(&supplier_wake_sem[i]);
                pthread_mutex_unlock(&table_mutex);

                sem_wait(&ingredient_avail_sem[i]);

                pthread_mutex_lock(&table_mutex);
                waiting_enthusiasts[i]--;
            }

            /* Procure 1 pouch */
            pouches[i]--;
            pthread_mutex_unlock(&table_mutex);
        }

        /* Prepare and drink tea */
        pthread_mutex_lock(&table_mutex);
        printf("\033[0;92mEnthusiast %d prepared and is drinking tea (Recipe %d/%d).\033[0m\n",
               id + 1, r, num_recipes);
        fflush(stdout);
        pthread_mutex_unlock(&table_mutex);

        usleep((useconds_t)(rand_r(&seed) % 5000));
    }

    return NULL;
}

int main(void) {
    srand((unsigned int)time(NULL));

    /* Display header */
    printf("CS 370 Project 5 - Tea Enthusiast Problem - Solved by Maddie Saxby\n\n");

    /* Initialize global arrays, mutex, and semaphores */
    if (pthread_mutex_init(&table_mutex, NULL) != 0) {
        perror("Failed to initialize mutex");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < NUM_SUPPLIERS; i++) {
        pouches[i] = 4;
        waiting_enthusiasts[i] = 0;
        if (sem_init(&supplier_wake_sem[i], 0, 0) != 0 ||
            sem_init(&ingredient_avail_sem[i], 0, 0) != 0) {
            perror("Failed to initialize semaphore");
            return EXIT_FAILURE;
        }
        printf("Supplier of %s initialized with %d pouches\n",
               INGREDIENT_NAMES[i], pouches[i]);
    }
    printf("\n");

    pthread_t suppliers[NUM_SUPPLIERS];
    pthread_t enthusiasts[NUM_ENTHUSIASTS];

    /* Create 9 supplier threads (batch size between 1 and 10) */
    for (int i = 0; i < NUM_SUPPLIERS; i++) {
        SupplierArgs *s_args = malloc(sizeof(SupplierArgs));
        if (s_args == NULL) {
            perror("Failed to allocate supplier args");
            return EXIT_FAILURE;
        }
        s_args->id = i;
        s_args->batch_size = (rand() % 10) + 1;

        if (pthread_create(&suppliers[i], NULL, supplier_routine, s_args) != 0) {
            perror("Failed to create supplier thread");
            free(s_args);
            return EXIT_FAILURE;
        }
    }

    /* Create 18 tea enthusiast threads (recipes between 15 and 25) */
    for (int i = 0; i < NUM_ENTHUSIASTS; i++) {
        EnthusiastArgs *e_args = malloc(sizeof(EnthusiastArgs));
        if (e_args == NULL) {
            perror("Failed to allocate enthusiast args");
            return EXIT_FAILURE;
        }
        e_args->id = i;
        e_args->num_recipes = (rand() % 11) + 15; /* 15 to 25 */

        if (pthread_create(&enthusiasts[i], NULL, enthusiast_routine, e_args) != 0) {
            perror("Failed to create enthusiast thread");
            free(e_args);
            return EXIT_FAILURE;
        }
    }

    /* Wait for all tea enthusiast threads to complete */
    for (int i = 0; i < NUM_ENTHUSIASTS; i++) {
        pthread_join(enthusiasts[i], NULL);
    }

    /* Signal supplier threads to terminate cleanly */
    pthread_mutex_lock(&table_mutex);
    program_done = true;
    pthread_mutex_unlock(&table_mutex);

    for (int i = 0; i < NUM_SUPPLIERS; i++) {
        sem_post(&supplier_wake_sem[i]);
        pthread_join(suppliers[i], NULL);
    }

    /* Cleanup synchronization primitives */
    for (int i = 0; i < NUM_SUPPLIERS; i++) {
        sem_destroy(&supplier_wake_sem[i]);
        sem_destroy(&ingredient_avail_sem[i]);
    }
    pthread_mutex_destroy(&table_mutex);

    printf("\nAll enthusiasts done!\n");
    return EXIT_SUCCESS;
}