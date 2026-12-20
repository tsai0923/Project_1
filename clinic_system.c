#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_NAME 64
#define MAX_QUEUE 100
#define MAX_STACK 100

typedef struct Patient {
    int id;
    char name[MAX_NAME];
    int severity;     
    int visited;      
    struct Patient *next;
} Patient;

typedef struct {
    int patient_ids[MAX_QUEUE];
    int front;
    int rear;
    int count;
} PatientQueue;

typedef enum {
    OP_REGISTER = 1
} OpType;

typedef struct {
    OpType type;
    int patient_id;
} UndoAction;

typedef struct {
    UndoAction items[MAX_STACK];
    int top;
} ActionStack;

void init_queue(PatientQueue *q) {
    q->front = 0;
    q->rear = -1;
    q->count = 0;
}

int is_queue_empty(const PatientQueue *q) {
    return q->count == 0;
}

int is_queue_full(const PatientQueue *q) {
    return q->count == MAX_QUEUE;
}

int enqueue(PatientQueue *q, int id) {
    if (is_queue_full(q)) return 0;
    q->rear = (q->rear + 1) % MAX_QUEUE;
    q->patient_ids[q->rear] = id;
    q->count++;
    return 1;
}

int dequeue(PatientQueue *q, int *out_id) {
    if (is_queue_empty(q)) return 0;
    *out_id = q->patient_ids[q->front];
    q->front = (q->front + 1) % MAX_QUEUE;
    q->count--;
    return 1;
}

int remove_id_from_queue(PatientQueue *q, int target_id) {
    if (is_queue_empty(q)) return 0;
    PatientQueue temp;
    init_queue(&temp);
    int removed = 0;
    int id;
    while (dequeue(q, &id)) {
        if (!removed && id == target_id) {
            removed = 1;
            continue;
        }
        enqueue(&temp, id);
    }
    *q = temp;
    return removed;
}

void init_stack(ActionStack *s) {
    s->top = -1;
}

int push_action(ActionStack *s, OpType type, int id) {
    if (s->top >= MAX_STACK - 1) return 0;
    s->items[++(s->top)].type = type;
    s->items[s->top].patient_id = id;
    return 1;
}

int pop_action(ActionStack *s, UndoAction *out) {
    if (s->top < 0) return 0;
    *out = s->items[(s->top)--];
    return 1;
}

Patient *find_patient(Patient *head, int id) {
    for (Patient *cur = head; cur != NULL; cur = cur->next) {
        if (cur->id == id) return cur;
    }
    return NULL;
}

Patient *insert_patient(Patient *head, int id, const char *name, int severity) {
    Patient *node = (Patient *)malloc(sizeof(Patient));
    if (!node) {
        perror("malloc failed");
        exit(EXIT_FAILURE);
    }
    node->id = id;
    snprintf(node->name, MAX_NAME, "%s", name);
    node->severity = severity;
    node->visited = 0;
    node->next = head;
    return node;
}

Patient *delete_patient(Patient *head, int id, int *deleted) {
    Patient *cur = head, *prev = NULL;
    *deleted = 0;
    while (cur != NULL) {
        if (cur->id == id) {
            if (prev == NULL) head = cur->next;
            else prev->next = cur->next;
            free(cur);
            *deleted = 1;
            return head;
        }
        prev = cur;
        cur = cur->next;
    }
    return head;
}

typedef struct {
    int id;
    char name[MAX_NAME];
    int severity;
    int visited;
} PatientSnapshot;

void print_sorted_patients(Patient *head, int by_severity) {
    int n = 0;
    for (Patient *cur = head; cur != NULL; cur = cur->next) n++;
    if (n == 0) {
        printf("目前沒有任何病人資料。\n");
        return;
    }

    PatientSnapshot *arr = (PatientSnapshot *)malloc(sizeof(PatientSnapshot) * (size_t)n);
    if (!arr) return;

    int idx = 0;
    for (Patient *cur = head; cur != NULL; cur = cur->next) {
        arr[idx].id = cur->id;
        snprintf(arr[idx].name, MAX_NAME, "%s", cur->name);
        arr[idx].severity = cur->severity;
        arr[idx].visited = cur->visited;
        idx++;
    }

    for (int i = 1; i < n; i++) {
        PatientSnapshot key = arr[i];
        int j = i - 1;
        while (j >= 0) {
            int should_swap = by_severity
                ? (arr[j].severity < key.severity ||
                   (arr[j].severity == key.severity && arr[j].id > key.id))
                : (arr[j].id > key.id);
            if (!should_swap) break;
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }

    printf("\n%-6s %-16s %-8s %-10s\n", "編號", "姓名", "嚴重度", "狀態");
    printf("--------------------------------------------\n");
    for (int i = 0; i < n; i++) {
        printf("%-6d %-16s %-8d %-10s\n",
               arr[i].id, arr[i].name, arr[i].severity,
               arr[i].visited ? "已看診" : "候診中");
    }
    free(arr);
}

void print_queue(const PatientQueue *q, Patient *head) {
    if (is_queue_empty(q)) {
        printf("候診佇列目前為空。\n");
        return;
    }
    printf("目前候診順序 (Front -> Rear): ");
    for (int i = 0; i < q->count; i++) {
        int idx = (q->front + i) % MAX_QUEUE;
        int id = q->patient_ids[idx];
        Patient *p = find_patient(head, id);
        printf("[%d:%s(Lv.%d)]%s",
               id, p ? p->name : "?", p ? p->severity : 0,
               (i == q->count - 1) ? "\n" : " -> ");
    }
}

void free_list(Patient *head) {
    while (head != NULL) {
        Patient *next = head->next;
        free(head);
        head = next;
    }
}

int main(void) {
    Patient *head = NULL;
    PatientQueue queue;
    ActionStack undo_stack;
    init_queue(&queue);
    init_stack(&undo_stack);

    int next_id = 1;
    int choice;

    while (1) {
        printf("\n=== 簡易掛號／候診系統 ===\n");
        printf("1. 病人掛號\n");
        printf("2. 叫號看診 (Dequeue)\n");
        printf("3. 撤銷最後一次掛號 (Undo / Stack)\n");
        printf("4. 查詢病人編號\n");
        printf("5. 依嚴重度排序檢視\n");
        printf("6. 依編號排序檢視\n");
        printf("7. 顯示目前候診佇列\n");
        printf("0. 離開\n");
        printf("請選擇: ");
        if (scanf("%d", &choice) != 1) break;

        if (choice == 0) {
            break;
        } else if (choice == 1) {
            char name[MAX_NAME];
            int severity;
            printf("輸入病人姓名: ");
            scanf("%63s", name);
            printf("輸入嚴重度 (1-5): ");
            scanf("%d", &severity);
            if (severity < 1) severity = 1;
            if (severity > 5) severity = 5;

            if (is_queue_full(&queue)) {
                printf("候診佇列已滿，無法掛號。\n");
                continue;
            }
            int id = next_id++;
            head = insert_patient(head, id, name, severity);
            enqueue(&queue, id);
            push_action(&undo_stack, OP_REGISTER, id);
            printf("掛號成功！編號 #%d（%s, Lv.%d）\n", id, name, severity);
        } else if (choice == 2) {
            int id;
            if (!dequeue(&queue, &id)) {
                printf("目前沒有候診病人。\n");
            } else {
                Patient *p = find_patient(head, id);
                if (p) p->visited = 1;
                printf("請 #%d %s 進入診間看診。\n", id, p ? p->name : "未知");
            }
        } else if (choice == 3) {
            UndoAction act;
            if (!pop_action(&undo_stack, &act)) {
                printf("沒有可撤銷的操作。\n");
            } else if (act.type == OP_REGISTER) {
                Patient *p = find_patient(head, act.patient_id);
                if (p && p->visited) {
                    printf("編號 #%d 已看診，無法撤銷掛號。\n", act.patient_id);
                } else {
                    int deleted = 0;
                    remove_id_from_queue(&queue, act.patient_id);
                    head = delete_patient(head, act.patient_id, &deleted);
                    printf("已撤銷掛號：編號 #%d。\n", act.patient_id);
                }
            }
        } else if (choice == 4) {
            int id;
            printf("輸入要查詢的病人編號: ");
            scanf("%d", &id);
            Patient *p = find_patient(head, id);
            if (!p) printf("查無此病人編號。\n");
            else printf("編號 #%d | 姓名: %s | 嚴重度: %d | 狀態: %s\n",
                        p->id, p->name, p->severity, p->visited ? "已看診" : "候診中");
        } else if (choice == 5) {
            print_sorted_patients(head, 1);
        } else if (choice == 6) {
            print_sorted_patients(head, 0);
        } else if (choice == 7) {
            print_queue(&queue, head);
        } else {
            printf("無效的選項。\n");
        }
    }

    free_list(head);
    return 0;
}