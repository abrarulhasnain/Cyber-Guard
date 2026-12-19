// network_loader.h - Reads data/network.txt into Graph + AVL tree. Owner: M3
#pragma once
#include "common.h"
#include "ds/graph.h"
#include "ds/avl.h"

bool loadNetwork(const char* path, Graph& g, AVLTree<DeviceInfo>& devices);