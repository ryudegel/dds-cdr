bool core_check();
bool serialization_check();
#ifdef _WIN32
#define TEST_EXPORT __declspec(dllexport)
#else
#define TEST_EXPORT __attribute__((visibility("default")))
#endif
extern "C" TEST_EXPORT int dds_consumer_check() {
    return core_check() && serialization_check() ? 0 : 1;
}
