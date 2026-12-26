#include "app/process/entry.h"

int main(int argc, char** argv)
{
    return motedeck::app::runCoreEntry(argc, argv, motedeck::ProcessRole::Receiver);
}
