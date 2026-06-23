#pragma once

typedef enum {
    CZIP_OK = 0,
    CZIP_ERR_GENERAL = 1,
    CZIP_ERR_CLI = 2,
    CZIP_ERR_IO = 3,
    CZIP_ERR_INTEGRITY = 4,
    CZIP_ERR_FORMAT = 5,
    CZIP_ERR_NOMEM = 6
} CzipExitCode;
