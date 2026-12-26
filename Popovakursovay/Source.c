#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <locale.h>

#define MAX_BUFFER_SIZE 100
#define MAX_ARCHIVE_SIZE 1000

typedef struct {
    int h;
    int m;
    char node[64];
    int requests;
    int response;
} Event;

Event current_buffer[MAX_BUFFER_SIZE];
int current_count = 0;

Event archive[MAX_ARCHIVE_SIZE];
int archive_count = 0;

int stat_received = 0;
int stat_duplicates = 0;
int stat_archived = 0;


int read_event(FILE* file, Event* e) {
    char line[256];
    if (fgets(line, sizeof(line), file) == NULL) return 0;
    if (sscanf(line, "%d:%d %63s %d %d",
        &e->h, &e->m, e->node, &e->requests, &e->response) == 5) {
        return 1;
    }
    return 0;
}

int is_duplicate(Event a, Event b) {
    return (strcmp(a.node, b.node) == 0 &&
        a.requests == b.requests &&
        a.response == b.response);
}

int remove_duplicates(Event* buffer, int count) {
    if (count == 0) return 0;
    int new_count = 1;
    for (int i = 1; i < count; i++) {
        int duplicate_found = 0;
        for (int j = 0; j < new_count; j++) {
            if (is_duplicate(buffer[i], buffer[j])) {
                duplicate_found = 1;
                break;
            }
        }
        if (!duplicate_found) {
            buffer[new_count] = buffer[i];
            new_count++;
        }
        else {
            stat_duplicates++;
        }
    }
    return new_count;
}


int find_closest(Event* buffer, int count, int target) {
    if (count == 0) return -1;
    int best_index = 0;
    int min_diff = abs(buffer[0].requests - target);
    for (int i = 1; i < count; i++) {
        int diff = abs(buffer[i].requests - target);
        if (diff < min_diff) {
            min_diff = diff;
            best_index = i;
        }
    }
    return best_index;
}


void sort_by_time(Event* buffer, int count) {
    for (int i = 0; i < count - 1; i++) {
        for (int j = 0; j < count - i - 1; j++) {
            if (buffer[j].h > buffer[j + 1].h ||
                (buffer[j].h == buffer[j + 1].h && buffer[j].m > buffer[j + 1].m)) {
                Event temp = buffer[j];
                buffer[j] = buffer[j + 1];
                buffer[j + 1] = temp;
            }
        }
    }
}


void write_archive(Event* buffer, int count) {
    for (int i = 0; i < count; i++) {
        if (archive_count < MAX_ARCHIVE_SIZE) {
            archive[archive_count++] = buffer[i];
        }
        else {
            printf("Архив переполнен! Запись %d не добавлена.\n", i);
        }
    }
}


void save_archive_to_file() {
    FILE* f = fopen("archive.txt", "w");
    if (!f) {
        printf("Ошибка: не удалось открыть archive.txt для записи.\n");
        return;
    }
    for (int i = 0; i < archive_count; i++) {
        fprintf(f, "%02d:%02d %s %d %d\n",
            archive[i].h, archive[i].m,
            archive[i].node,
            archive[i].requests,
            archive[i].response);
    }
    fclose(f);
    printf("Архив успешно сохранен в файл archive.txt!\n");
}

void process_archive(Event* buffer, int* count, int target) {
    if (*count == 0) {
        printf("Буфер пуст. Обрабатывать нечего.\n");
        return;
    }

    printf("\n--- Обработка накопленных данных ---\n");
    *count = remove_duplicates(buffer, *count);

    int closest_idx = find_closest(buffer, *count, target);
    if (closest_idx != -1) {
        printf("Ближайший к %d: [%02d:%02d] Node: %s, Req: %d, Resp: %d\n",
            target, buffer[closest_idx].h, buffer[closest_idx].m,
            buffer[closest_idx].node,
            buffer[closest_idx].requests,
            buffer[closest_idx].response);
    }

    sort_by_time(buffer, *count);
    write_archive(buffer, *count);
    stat_archived += *count;

    *count = 0;
    printf("Данные обработаны и перенесены в архив.\n");
}


void print_menu() {
    printf("\n================ СЕРВИС АНАЛИТИКИ ================\n");
    printf("1. Загрузить и обработать поток сообщений из файла (input.txt)\n");
    printf("2. Ввести одно сообщение вручную\n");
    printf("3. Показать текущий оперативный буфер (%d/%d)\n", current_count, MAX_BUFFER_SIZE);
    printf("4. Показать накопленный очищенный архив (%d записей)\n", archive_count);
    printf("5. Поиск: найти запись с ближайшим значением requests\n");
    printf("6. Принудительно сбросить текущий буфер в архив и вывести статистику\n");
    printf("7. Выход\n");
    printf("Выберите пункт меню: ");
}

void show_buffer() {
    printf("\n=== Текущий оперативный буфер (всего: %d) ===\n", current_count);
    if (current_count == 0) { printf("Буфер пуст.\n"); return; }
    printf("Время  | Узел (node) | Requests | Response\n");
    printf("-------+-------------+----------+---------\n");
    for (int i = 0; i < current_count; i++) {
        printf("%02d:%02d  | %-11s | %-8d | %d\n",
            current_buffer[i].h, current_buffer[i].m,
            current_buffer[i].node,
            current_buffer[i].requests,
            current_buffer[i].response);
    }
}

void show_archive() {
    printf("\n=== Накопленный очищенный архив (всего: %d) ===\n", archive_count);
    if (archive_count == 0) { printf("Архив пуст.\n"); return; }
    printf("Время  | Узел (node) | Requests | Response\n");
    printf("-------+-------------+----------+---------\n");
    for (int i = 0; i < archive_count; i++) {
        printf("%02d:%02d  | %-11s | %-8d | %d\n",
            archive[i].h, archive[i].m,
            archive[i].node,
            archive[i].requests,
            archive[i].response);
    }
}


void ensure_input_file_has_data() {
    FILE* f = fopen("input.txt", "r");
    if (!f) {
        f = fopen("input.txt", "w");
        if (f) {
            fprintf(f, "10:00 node1 100 5\n");
            fprintf(f, "10:15 node2 200 3\n");
            fprintf(f, "10:30 node1 100 5\n");  
            fprintf(f, "10:45 node3 150 4\n");
            fprintf(f, "11:05 node4 300 2\n");   
            fprintf(f, "11:20 node2 200 3\n");   
            fclose(f);
            printf("Создан тестовый файл input.txt с демонстрационными данными.\n");
        }
        return;
    }

    
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fclose(f);

    if (size == 0) {
        f = fopen("input.txt", "w");
        if (f) {
            fprintf(f, "10:00 node1 100 5\n");
            fprintf(f, "10:15 node2 200 3\n");
            fprintf(f, "10:30 node1 100 5\n");
            fprintf(f, "10:45 node3 150 4\n");
            fprintf(f, "11:05 node4 300 2\n");
            fprintf(f, "11:20 node2 200 3\n");
            fclose(f);
            printf("Файл input.txt был пуст — заполнен тестовыми данными.\n");
        }
    }
}


int main() {
    setlocale(LC_ALL, "Russian");
    int choice;
    int target_search = 100;

    ensure_input_file_has_data();

    while (1) {
        print_menu();
        if (scanf("%d", &choice) != 1) {
            while (getchar() != '\n');
            printf("Ошибка ввода. Введите число.\n");
            continue;
        }

        if (choice == 1) {
            /* --- Загрузка из файла --- */
            FILE* input_file = fopen("input.txt", "r");
            if (!input_file) {
                printf("Ошибка: не удалось открыть input.txt\n");
                continue;
            }

            Event temp;
            int added = 0;
            printf("Обработка файла...\n");

          
            if (current_count > 0) {
                printf("В буфере остались данные — сбрасываем в архив перед загрузкой.\n");
                process_archive(current_buffer, &current_count, target_search);
            }

            while (read_event(input_file, &temp)) {
                stat_received++;
                if (current_count < MAX_BUFFER_SIZE) {
                    current_buffer[current_count++] = temp;
                    added++;

                   
                    if (current_count > 1) {
                        int first_time = current_buffer[0].h * 60 + current_buffer[0].m;
                        int last_time = current_buffer[current_count - 1].h * 60 + current_buffer[current_count - 1].m;

                        if (last_time - first_time >= 60) {
                            process_archive(current_buffer, &current_count, target_search);
                        }
                    }
                }
                else {
                    printf("Буфер переполнен! Часть данных не поместилась.\n");
                    break;
                }
            }
            fclose(input_file);

          
            if (current_count > 0) {
                process_archive(current_buffer, &current_count, target_search);
            }
            printf("Файл обработан. Добавлено строк: %d\n", added);

            save_archive_to_file();

        }
        else if (choice == 2) {
           
            if (current_count >= MAX_BUFFER_SIZE) {
                printf("Буфер переполнен! Обработайте данные.\n");
                continue;
            }
            Event temp;
            printf("Введите сообщение в формате <час:минута узел requests response>\n");
            printf("(пример: 10:15 node1 100 5): ");

            if (scanf("%d:%d %63s %d %d",
                &temp.h, &temp.m, temp.node,
                &temp.requests, &temp.response) == 5) {
                stat_received++;
                current_buffer[current_count++] = temp;
                printf("Событие добавлено в оперативный буфер (%d/%d).\n",
                    current_count, MAX_BUFFER_SIZE);

                if (current_count > 1) {
                    int first_time = current_buffer[0].h * 60 + current_buffer[0].m;
                    int last_time = current_buffer[current_count - 1].h * 60 + current_buffer[current_count - 1].m;
                    if (last_time - first_time >= 60) {
                        printf("Превышен регламент 60 минут!\n");
                        process_archive(current_buffer, &current_count, target_search);
                        save_archive_to_file();
                    }
                }
            }
            else {
                printf("Ошибка формата ввода. Попробуйте снова.\n");
                while (getchar() != '\n');
            }
        }
        else if (choice == 3) {
            show_buffer();
        }
        else if (choice == 4) {
            show_archive();
        }
        else if (choice == 5) {
            if (archive_count == 0) {
                printf("Архив пуст. Сначала обработайте данные.\n");
                continue;
            }
            int target;
            printf("Введите значение requests для поиска: ");
            if (scanf("%d", &target) == 1) {
                int idx = find_closest(archive, archive_count, target);
                if (idx != -1) {
                    printf("Найдено: Время %02d:%02d, Node: %s, Req: %d, Resp: %d (разница: %d)\n",
                        archive[idx].h, archive[idx].m, archive[idx].node,
                        archive[idx].requests, archive[idx].response,
                        abs(archive[idx].requests - target));
                }
            }
            else {
                while (getchar() != '\n');
            }
        }
        else if (choice == 6) {
            process_archive(current_buffer, &current_count, target_search);

            printf("\n=== Итоговая статистика ===\n");
            printf("Всего получено записей: %d\n", stat_received);
            printf("Отброшено дубликатов: %d\n", stat_duplicates);
            printf("Записано в архив: %d\n", stat_archived);

            save_archive_to_file();
        }
        else if (choice == 7) {
            save_archive_to_file();
            printf("Выход из программы.\n");
            break;
        }
        else {
            printf("Неверный пункт меню. Попробуйте снова.\n");
        }
    }

    return 0;
}
