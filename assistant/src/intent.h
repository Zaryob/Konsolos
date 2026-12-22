// Everyday words that say at once what the user wants, in Turkish and English. They answer
// without the model, which needs seconds and is not always installed.
#pragma once

#include <QString>

namespace assistant {

// The id of the screen for "my headphones do not connect"; empty if no word is known.
QString screenFor(const QString &question);

// English words to search the packages with for "çizim programı"; empty if no word is known.
QString searchWordsFor(const QString &question);

// Whether the question has this name in it as words of its own.
bool mentions(const QString &question, const QString &name);

} // namespace assistant
