// Turns the shadowing and narrowing warnings back on after tier0/platform.h switched them off for the imported
// trees. A file we wrote inside an imported project includes this after its last header, so the imported headers
// stay quiet and the file's own code is checked. Whole projects of ours define STRICT_WARNINGS instead.
#ifdef _MSC_VER
#pragma warning( default : 4456 4457 4458 4459 4838 )
#endif
