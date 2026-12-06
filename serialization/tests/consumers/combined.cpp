bool core_check();
bool serialization_check();
int main() { return core_check() && serialization_check() ? 0 : 1; }
