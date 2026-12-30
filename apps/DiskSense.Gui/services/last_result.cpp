#include "services/last_result.h"

LastResult::LastResult(const LSMIndex& index, QObject* parent)
    : QObject(parent)
    , m_index(index) {}
