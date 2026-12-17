#pragma once
namespace net
{
void start(const char *root); // looks for updates in the background
void stop();				  // waits until the card is in a safe state
}
