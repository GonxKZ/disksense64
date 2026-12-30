#ifndef SERVICES_FOLLOW_TASK_H
#define SERVICES_FOLLOW_TASK_H

#include "modules/frontend/widgets/progress_row.h"
#include "services/background_tasks.h"

class QPushButton;

// Says in the row how the task goes and lets the person cancel it there. The button that has started it is off until
// it ends, so that it cannot be started twice. How it has ended is written too, unless whoever shows the result has
// already said it with ProgressRow::end().
void followTask(Task* task, ProgressRow* row, QPushButton* starter, const QString& text);

#endif // SERVICES_FOLLOW_TASK_H
