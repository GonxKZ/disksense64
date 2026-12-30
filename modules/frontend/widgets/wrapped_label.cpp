#include "modules/frontend/widgets/wrapped_label.h"

namespace modules::frontend::widgets {

QLabel* createWrappedLabel(const QString& text) {
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    // A name without spaces cannot be split, and the label would ask for room for all of it
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    // After the policy, because it adds there that the height depends on the width
    label->setWordWrap(true);
    return label;
}

} // namespace modules::frontend::widgets
