#ifndef ATG_ENGINE_SIM_FILE_DIALOG_H
#define ATG_ENGINE_SIM_FILE_DIALOG_H

#include <string>

// Shows the native "Open file" dialog for engine simulator scripts (*.mr).
// Returns the chosen absolute path, or an empty string if cancelled.
// The current working directory is left unchanged.
std::string openScriptFileDialog(
    const std::string &title,
    const std::string &initialDirectory);

#endif /* ATG_ENGINE_SIM_FILE_DIALOG_H */
