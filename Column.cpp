/** Course: CSC2210
Instructor: Dr. Ukegbu 
Last Modifier: Liam Salas 
Last Modified: 2026-12-06
**/

#include "Column.h"
using namespace std;

Column::Column() {}

Column::~Column() {
    delete[] values;
}

void Column::setName(const string& newName) {
    name = newName;
}

string Column::getName() const {
    return name;
}

void Column::addValue(const string& value) {
    if (size == capacity) {
        grow();
    }
    values[size] = value;
    size++;
}

bool Column::setValue(int index, const string& value) {
    if (index < 0 || index >= size) {
        return false;
    }
    values[index] = value;
    return true;
}

// Removes the value at index and moves every value after it down one spot.
bool Column::removeValue(int index) {
    if (index < 0 || index >= size) {
        return false;
    }
    for (int i = index; i < size - 1; i++) {
        values[i] = values[i + 1];
    }
    values[size - 1] = ""; // Clear the old last spot.
    size--;
    return true;
}

// Puts a value at index and moves every value from index onward up one spot.
// This is the opposite of removeValue, so a deleted value can be put back.
bool Column::insertValueAt(int index, const string& value) {
    if (index < 0 || index > size) {
        return false;
    }
    if (size == capacity) {
        grow();
    }
    for (int i = size; i > index; i--) {
        values[i] = values[i - 1];
    }
    values[index] = value;
    size++;
    return true;
}

string Column::getValue(int index) const {
    if (index < 0 || index >= size) {
        return "";
    }
    return values[index];
}

int Column::getSize() const {
    return size;
}

void Column::grow() {
    int newCapacity{capacity == 0 ? 4 : capacity * 2};
    string* newValues{new string[newCapacity]};
    for (int i = 0; i < size; i++) {
        newValues[i] = values[i];
    }
    delete[] values; // Free the old array before using the new one.
    values = newValues;
    capacity = newCapacity;
}
