#include <libqt6c.h>
#include <pthread.h>
#include <time.h>

#define MIN_THREADS 4
#define MAX_THREADS 16

typedef struct Worker {
    QListWidget* list;
    uint32_t rows[MAX_THREADS];
    size_t num_rows;
    bool running;
    pthread_t thread;
} Worker;

void async_update(void* arg1, void* arg2, void* arg3) {
    QListWidget* list = (QListWidget*)arg1;
    int* row = (int*)arg2;
    int* value = (int*)arg3;

    char buffer[32];
    snprintf(buffer, sizeof(buffer), "Row %d: %d", *row, *value);
    QListWidgetItem* item = q_listwidget_item(list, *row);
    if (item != NULL)
        q_listwidgetitem_set_text(item, buffer);
}

void* run_worker(void* arg) {
    srand(time(NULL));

    Worker* worker = (Worker*)arg;
    while (worker->running) {
        int row = rand() % worker->num_rows;
        worker->rows[row] += 1;

        q_mainthread_async3(async_update, worker->list, &row, &worker->rows[row]);
        usleep(100);
    }
    return NULL;
}

void on_clicked(void* self) {
    QVariant* variant = q_pushbutton_property(self, "button_data");
    uint64_t ptr_val = q_variant_to_u_long_long(variant);
    Worker* worker = (Worker*)ptr_val;
    q_variant_delete(variant);

    if (worker->running) {
        worker->running = false;
        q_pushbutton_set_text(self, "Start!");
    } else {
        worker->running = true;
        pthread_create(&worker->thread, NULL, run_worker, worker);
        q_pushbutton_set_text(self, "Stop!");
    }
}

int main(int argc, char* argv[]) {
    QApplication* qapp = q_application_new(&argc, argv);

    size_t row_count = sysconf(_SC_NPROCESSORS_ONLN);
    row_count = row_count < MIN_THREADS   ? MIN_THREADS
                : row_count > MAX_THREADS ? MAX_THREADS
                                          : row_count;

    // This will serve as our parent object. When we deallocate it, all the
    // children will be deallocated as well. Because this is not
    // allocated with memory visible to C, we need to be mindful of
    // memory leaks.
    QMainWindow* window = q_mainwindow_new2();

    q_mainwindow_set_fixed_size2(window, 250, 30 * row_count + 70);
    q_mainwindow_set_window_title(window, "Qt 6 Main Thread Example");

    QWidget* widget = q_widget_new(window);
    QVBoxLayout* layout = q_vboxlayout_new(widget);
    q_mainwindow_set_central_widget(window, widget);

    QListWidget* list = q_listwidget_new(widget);
    char buf[32];
    q_vboxlayout_add_widget(layout, list);

    for (size_t i = 0; i < row_count; i++) {
        snprintf(buf, sizeof(buf), "Row %zu: 0", i);
        q_listwidget_add_item(list, buf);
    }

    QPushButton* button = q_pushbutton_new5("Start!", widget);
    q_pushbutton_on_clicked(button, on_clicked);
    q_vboxlayout_add_widget(layout, button);

    Worker worker = {
        .list = list,
        .num_rows = row_count,
    };

    // Create a QVariant to store the pointer and use Qt's property system
    // to store it on the button
    QVariant* variant = q_variant_new7((intptr_t)&worker);
    q_pushbutton_set_property(button, "button_data", variant);

    q_mainwindow_show(window);

    int result = q_application_exec();

    worker.running = false;

    q_variant_delete(variant);
    q_mainwindow_delete(window);
    q_application_delete(qapp);

    return result;
}
