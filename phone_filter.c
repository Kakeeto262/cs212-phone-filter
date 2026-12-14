#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

/* Both workers share the output stream and its mutex. */
typedef struct {
    FILE *input;
    const char *input_name;
    FILE *output;
    pthread_mutex_t *output_mutex;
    int failed;
} Worker;

/* The assignment specifies either 9 digits or XXX-XXX-XXXX. */
static int valid_phone(const char *line, size_t length)
{
    if (length != 9 && length != 12) return 0;
    for (size_t i = 0; i < length; ++i) {
        if (length == 12 && (i == 3 || i == 7)) {
            if (line[i] != '-') return 0;
        } else if (line[i] < '0' || line[i] > '9') {
            return 0;
        }
    }
    return 1;
}

static void *filter_file(void *arg)
{
    Worker *worker = arg;
    char *line = NULL;
    size_t capacity = 0;
    ssize_t count;

    while ((count = getline(&line, &capacity, worker->input)) != -1) {
        size_t length = (size_t)count;
        /* Accept Unix and Windows line endings; other spaces are not removed. */
        if (length > 0 && line[length - 1] == '\n') {
            --length;
            if (length > 0 && line[length - 1] == '\r') --length;
        }
        if (!valid_phone(line, length)) continue;

        int err = pthread_mutex_lock(worker->output_mutex);
        if (err != 0) {
            fprintf(stderr, "Could not lock output: %s\n", strerror(err));
            worker->failed = 1;
            break;
        }
        /* Hold the mutex across the number AND its newline. */
        int write_failed = fwrite(line, 1, length, worker->output) != length ||
                           fputc('\n', worker->output) == EOF;
        err = pthread_mutex_unlock(worker->output_mutex);
        if (write_failed || err != 0) {
            if (write_failed) fprintf(stderr, "Could not write output file.\n");
            if (err != 0) fprintf(stderr, "Could not unlock output: %s\n", strerror(err));
            worker->failed = 1;
            break;
        }
    }
    if (ferror(worker->input) || (!feof(worker->input) && count == -1)) {
        fprintf(stderr, "Could not read %s.\n", worker->input_name);
        worker->failed = 1;
    }
    free(line);
    return NULL;
}

int main(void)
{
    const char *names[2] = {"phone1.txt", "phone2.txt"};
    FILE *inputs[2] = {NULL, NULL};
    FILE *output = NULL;
    pthread_mutex_t mutex;
    pthread_t threads[2];
    Worker workers[2];
    int started = 0;
    int failed = 0;

    /* Open both inputs first, so a missing input does not erase old output. */
    for (int i = 0; i < 2; ++i) {
        inputs[i] = fopen(names[i], "r");
        if (inputs[i] == NULL) {
            fprintf(stderr, "Could not open %s: %s\n", names[i], strerror(errno));
            failed = 1;
            goto close_files;
        }
    }
    output = fopen("valid_phones.txt", "w");
    if (output == NULL) {
        fprintf(stderr, "Could not open valid_phones.txt: %s\n", strerror(errno));
        failed = 1;
        goto close_files;
    }
    int err = pthread_mutex_init(&mutex, NULL);
    if (err != 0) {
        fprintf(stderr, "Could not initialize mutex: %s\n", strerror(err));
        failed = 1;
        goto close_files;
    }
    for (int i = 0; i < 2; ++i) {
        workers[i] = (Worker){inputs[i], names[i], output, &mutex, 0};
        err = pthread_create(&threads[i], NULL, filter_file, &workers[i]);
        if (err != 0) {
            fprintf(stderr, "Could not create thread for %s: %s\n", names[i], strerror(err));
            failed = 1;
            break;
        }
        ++started;
    }
    for (int i = 0; i < started; ++i) {
        err = pthread_join(threads[i], NULL);
        if (err != 0) {
            /* Do not close streams or destroy a mutex a worker may still use. */
            fprintf(stderr, "Could not join thread: %s\n", strerror(err));
            return EXIT_FAILURE;
        }
        if (workers[i].failed) failed = 1;
    }
    err = pthread_mutex_destroy(&mutex);
    if (err != 0) {
        fprintf(stderr, "Could not destroy mutex: %s\n", strerror(err));
        failed = 1;
    }

close_files:
    for (int i = 0; i < 2; ++i) {
        if (inputs[i] != NULL && fclose(inputs[i]) == EOF) failed = 1;
    }
    if (output != NULL && fclose(output) == EOF) {
        fprintf(stderr, "Could not finish writing valid_phones.txt.\n");
        failed = 1;
    }
    if (failed) {
        fprintf(stderr, "Filtering failed; any output may be incomplete.\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
