#ifndef __TEST_OVERALL_09562649_9C15_413C_81EA_6B6EE98E9CBB_H__
#define __TEST_OVERALL_09562649_9C15_413C_81EA_6B6EE98E9CBB_H__

#include <gtest/gtest.h>

void OpenTestScript(const char* const filename);
void OverallTest(const float fps = 25, const int width = 1280, const int height = 720,
                 const double start = 0, const double end = 60);

TEST(OverallTest, xxx)
{
    OverallTest();
}


#endif // __TEST_OVERALL_09562649_9C15_413C_81EA_6B6EE98E9CBB_H__