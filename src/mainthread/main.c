#include <libqt6c.h>
#include <pthread.h>
#include <time.h>

#define MIN_THREADS 2
#define MAX_THREADS 16

typedef struct Counter {
    uint32_t counter;
    QLabel* label;
    bool running;
    pthread_t thread;
    char buffer[32];
} Counter;

// Data for the button, attached via Qt's property system
typedef struct ButtonData {
    Counter counters[MAX_THREADS];
    size_t num_counters;
} ButtonData;

void async_update(void* arg) {
    Counter* counter = (Counter*)arg;
    counter->counter++;
    snprintf(counter->buffer, sizeof(counter->buffer), "%d %ld", counter->counter, time(NULL));
    q_label_set_text(counter->label, counter->buffer);
}

void stop_counter(Counter* counter, size_t index) {
    if (counter->running) {
        counter->running = false;
        int ret = pthread_join(counter->thread, NULL);
        if (ret != 0)
            fprintf(stderr, "Failed to join thread %zu: %s\n", index, strerror(ret));
    }
}

void* run_counter(void* arg) {
    Counter* counter = (Counter*)arg;
    while (counter->running) {
        q_mainthread_async(async_update, counter);
        usleep(100);
    }
    return NULL;
}

void on_clicked(void* self) {
    QVariant* variant = q_pushbutton_property(self, "button_data");
    uint64_t ptr_val = q_variant_to_u_long_long(variant);
    ButtonData* data = (ButtonData*)ptr_val;
    q_variant_delete(variant);

    // Check if any counter is running
    bool is_running = false;
    for (size_t i = 0; i < data->num_counters; i++)
        if (data->counters[i].running) {
            is_running = true;
            break;
        }

    if (is_running) {
        // Stop all counters
        for (size_t i = 0; i < data->num_counters; i++)
            stop_counter(&data->counters[i], i);
        q_pushbutton_set_text(self, "Start!");
    } else {
        // Start all counters
        for (size_t i = 0; i < data->num_counters; i++) {
            Counter* counter = &data->counters[i];
            counter->running = true;
            pthread_create(&counter->thread, NULL, run_counter, counter);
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

    q_mainwindow_set_fixed_size2(window, 250, 50 * thread_count + 1);
    q_mainwindow_set_window_title(window, "Qt 6 Main Thread Example");

    QWidget* widget = q_widget_new(window);
    QVBoxLayout* layout = q_vboxlayout_new(widget);
    q_mainwindow_set_central_widget(window, widget);

    ButtonData button_data = {
        .num_counters = thread_count,
    };

    // Create a counter and state for each thread
    for (size_t i = 0; i < thread_count; i++) {
        QLabel* label = q_label_new(widget);
        q_label_set_alignment(label, QT_ALIGNMENTFLAG_ALIGNCENTER);
        q_label_set_text(label, "0 0");
        q_vboxlayout_add_widget(layout, label);

        button_data.counters[i].label = label;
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
        stop_counter(&button_data.counters[i], i);

    q_variant_delete(variant);
    q_mainwindow_delete(window);
    q_application_delete(qapp);

    return result;
}
