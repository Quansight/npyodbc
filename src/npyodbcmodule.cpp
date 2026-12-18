#include <Python.h>
#include "methodobject.h"
#include "modsupport.h"
#include "pyodbc.h"
#include "wrapper.h"
#include "textenc.h"
#include "connection.h"
#include "pyodbcmodule.h"
#include "cnxninfo.h"
#include "npcontainer.h"

#include "numpy/numpyconfig.h"
#include <sql.h>
#include <sqlext.h>

// pyodbc defines NullParamType in params.cpp but does not declare it in a header.
extern PyTypeObject NullParamType;

// Static types compute __module__ and __name__ from tp_name whenever they are read.
static void
set_type_names(void)
{
    ConnectionType.tp_name = "npyodbc.Connection";
    CursorType.tp_name = "npyodbc.Cursor";
    RowType.tp_name = "npyodbc.Row";
    CnxnInfoType.tp_name = "npyodbc.CnxnInfo";
    NullParamType.tp_name = "npyodbc.NullParam";
}

// PyErr_NewException stores the module name in the class dict, so it can be replaced afterwards.
static int
set_exception_modules(void)
{
    PyObject *exceptions[] = {Error, Warning, InterfaceError, DatabaseError, DataError,
                              OperationalError, IntegrityError, InternalError, ProgrammingError,
                              NotSupportedError};
    PyObject *name = PyUnicode_FromString("npyodbc");
    if (name == NULL) {
        return -1;
    }
    int result = 0;
    for (PyObject *exception : exceptions) {
        if (PyObject_SetAttrString(exception, "__module__", name) < 0) {
            result = -1;
            break;
        }
    }
    Py_DECREF(name);
    return result;
}

// pyodbc's Cursor_methods is static, so CursorType gets a copy of it with fetchdictarray appended.
static int
add_cursor_methods(void)
{
    // PyType_Ready reads tp_methods only once.
    if (PyType_HasFeature(&CursorType, Py_TPFLAGS_READY)) {
        return 0;
    }
    size_t count = 0;
    while (CursorType.tp_methods[count].ml_name != NULL) {
        count++;
    }
    // CursorType keeps pointers into the table until the process exits, so it is never freed.
    PyMethodDef *methods = (PyMethodDef *)PyMem_RawCalloc(count + 2, sizeof(PyMethodDef));
    if (methods == NULL) {
        PyErr_NoMemory();
        return -1;
    }
    memcpy(methods, CursorType.tp_methods, count * sizeof(PyMethodDef));
    methods[count] = {"fetchdictarray", (PyCFunction)Cursor_fetchdictarray,
                      METH_VARARGS | METH_KEYWORDS, fetchdictarray_doc};
    CursorType.tp_methods = methods;
    return 0;
}

PyMODINIT_FUNC
PyInit__npyodbc(void)
{
    set_type_names();
    if (add_cursor_methods() < 0) {
        return NULL;
    }
    PyObject *mod = initialize_pyodbc();
    if (mod == NULL) {
        PyErr_SetString(PyExc_ImportError, "Error initializing pyodbc.");
        return NULL;
    }
    if (set_exception_modules() < 0) {
        Py_DECREF(mod);
        return NULL;
    }

    // Add the numpy ABI version this package was compiled against
    PyModule_AddIntConstant(
        mod,
        "numpy_abi_version",
        NPY_VERSION
    );

    return mod;
}
