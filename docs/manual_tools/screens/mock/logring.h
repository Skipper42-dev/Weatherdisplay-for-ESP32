#pragma once
struct mock_log { template <class... A> void printf(const char *, A...) {} };
static mock_log Log;
