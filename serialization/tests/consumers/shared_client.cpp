#ifdef _WIN32
#define TEST_IMPORT __declspec(dllimport)
#else
#define TEST_IMPORT
#endif
extern "C" TEST_IMPORT int dds_consumer_check();
int main() { return dds_consumer_check(); }
