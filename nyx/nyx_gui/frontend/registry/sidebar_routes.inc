/* Stable page IDs. Column 1 of the router is a fixed set of five sections;
 * each route belongs to exactly one section and sections are never empty.
 * Order inside a section is the order shown in column 2. */
EXO_ROUTE(EXO_PAGE_BOOT,        "Boot",              EXO_SECTION_BOOT)
EXO_ROUTE(EXO_PAGE_ABOUT,       "Overview",          EXO_SECTION_HARDWARE)
EXO_ROUTE(EXO_PAGE_HARDWARE,    "Hardware",          EXO_SECTION_HARDWARE)
EXO_ROUTE(EXO_PAGE_DIAGNOSTICS, "Diagnostics",       EXO_SECTION_HARDWARE)
EXO_ROUTE(EXO_PAGE_VIRTUAL,     "Virtual Platform",  EXO_SECTION_PLATFORM)
EXO_ROUTE(EXO_PAGE_USB,         "Connectivity",      EXO_SECTION_PLATFORM)
EXO_ROUTE(EXO_PAGE_MANAGEMENT,  "Remote Management", EXO_SECTION_PLATFORM)
EXO_ROUTE(EXO_PAGE_TOOLS,       "Storage",           EXO_SECTION_STORAGE)
EXO_ROUTE(EXO_PAGE_MAINTENANCE, "Maintenance",       EXO_SECTION_STORAGE)
EXO_ROUTE(EXO_PAGE_SETUP,       "System Setup",      EXO_SECTION_SYSTEM)
EXO_ROUTE(EXO_PAGE_SECURITY,    "Security",          EXO_SECTION_SYSTEM)
EXO_ROUTE(EXO_PAGE_POWER,       "Power",             EXO_SECTION_SYSTEM)
