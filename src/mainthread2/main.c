#include <libqt6c.h>
#include <pthread.h>
#include <time.h>

#define MIN_THREADS 2
#define MAX_THREADS 16

typedef struct Worker {
    QProgressBar* bar;
    uint8_t progress;
    int32_t delay;
    bool running;
    pthread_t thread;
} Worker;

// Data for the button, attached via Qt's property system
typedef struct ButtonData {
    Worker workers[MAX_THREADS];
    size_t num_workers;
} ButtonData;

void async_update(void* arg1, void* arg2) {
    Worker* worker = (Worker*)arg1;
    int* value = (int*)arg2;
    q_progressbar_set_value(worker->bar, *value);
}

void stop_worker(Worker* worker, size_t index) {
    if (worker->running) {
        worker->running = false;
        int ret = pthread_join(worker->thread, NULL);
        if (ret != 0)
            fprintf(stderr, "Failed to join thread %zu: %s\n", index, strerror(ret));
    }
}

void* run_worker(void* arg) {
    Worker* worker = (Worker*)arg;
    while (worker->running) {
        worker->progress = (worker->progress + 1) % 101;
        q_mainthread_async2(async_update, worker, &worker->progress);
        usleep(worker->delay);
    }
    return NULL;
}

void on_clicked(void* self) {
    QVariant* variant = q_pushbutton_property(self, "button_data");
    uint64_t ptr_val = q_variant_to_u_long_long(variant);
    ButtonData* data = (ButtonData*)ptr_val;
    q_variant_delete(variant);

    // Check if any worker is running
    bool is_running = false;
    for (size_t i = 0; i < data->num_workers; i++)
        if (data->workers[i].running) {
            is_running = true;
            break;
        }

    if (is_running) {
        // Stop all workers
        for (size_t i = 0; i < data->num_workers; i++)
            stop_worker(&data->workers[i], i);
        q_pushbutton_set_text(self, "Start!");
    } else {
        // Start all workers
        for (size_t i = 0; i < data->num_workers; i++) {
            Worker* worker = &data->workers[i];
            worker->running = true;
            pthread_create(&worker->thread, NULL, run_worker, worker);
        }
        q_pushbutton_set_text(self, "Stop!");
    }
}

int main(int argc, char* argv[]) {
    QApplication* qapp = q_application_new(&argc, argv);

    size_t thread_count = sysconf(_SC_NPROCESSORS_ONLN);
    thread_count = thread_count < MIN_THREADS   ? MIN_THREADS
                   : thread_count > MAX_THREADS ? MAX_THREADS
                                                : thread_count;

    // This will serve as our parent object. When we deallocate it, all the
    // children will be deallocated as well. Because this is not
    // allocated with memory visible to C, we need to be mindful of
    // memory leaks.
    QMainWindow* window = q_mainwindow_new2();

    q_mainwindow_set_fixed_size2(window, 300, 40 * (thread_count + 1));
    q_mainwindow_set_window_title(window, "Qt 6 Main Thread Example");

    QWidget* widget = q_widget_new(window);
    QVBoxLayout* layout = q_vboxlayout_new(widget);
    q_mainwindow_set_central_widget(window, widget);

    ButtonData button_data = {
        .num_workers = thread_count,
    };

    // Create a worker and state for each thread
    for (size_t i = 0; i < thread_count; i++) {
        QProgressBar* bar = q_progressbar_new(widget);
        q_progressbar_set_range(bar, 0, 100);
        q_progressbar_set_value(bar, 0);
        q_vboxlayout_add_widget(layout, bar);

        button_data.workers[i].bar = bar;
        button_data.workers[i].delay = 15000 + i * 5000;
    }

    QPushButton* button = q_pushbutton_new5("Start!", widget);
    q_pushbutton_on_clicked(button, on_clicked);
    q_vboxlayout_add_widget(layout, button);

    // Create a QVariant to store the pointer and use Qt's property system
    // to store it on the button
    QVariant* variant = q_variant_new7((intptr_t)&button_data);
    q_pushbutton_set_property(button, "button_data", variant);

    q_mainwindow_show(window);

    int result = q_application_exec();

    for (size_t i = 0; i < thread_count; i++)
        stop_worker(&button_data.workers[i], i);

    q_variant_delete(variant);
    q_mainwindow_delete(window);
    q_application_delete(qapp);

    return result;
}
