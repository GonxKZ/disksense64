#ifndef MODULES_FRONTEND_WIDGETS_WRAPPED_LABEL_H
#define MODULES_FRONTEND_WIDGETS_WRAPPED_LABEL_H

#include <QLabel>

namespace modules::frontend::widgets {

// A label for a text that may have the name of a file inside. It is not read as HTML and, if it is long, it takes more
// lines and does not widen the window.
QLabel* createWrappedLabel(const QString& text = {});

} // namespace modules::frontend::widgets

using modules::frontend::widgets::createWrappedLabel;

#endif // MODULES_FRONTEND_WIDGETS_WRAPPED_LABEL_H
