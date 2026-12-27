#include "session.hpp"

#include <jni.h>

#include <stdexcept>
#include <string>

namespace {

qforge::Session* require_session(jlong handle) {
    if (handle == 0) throw std::invalid_argument("session is closed");
    return reinterpret_cast<qforge::Session*>(handle);
}

std::string to_string(JNIEnv* env, jstring value) {
    if (!value) return {};
    const char* chars = env->GetStringUTFChars(value, nullptr);
    std::string out = chars ? chars : "";
    if (chars) env->ReleaseStringUTFChars(value, chars);
    return out;
}

jstring to_jstring(JNIEnv* env, const std::string& value) {
    return env->NewStringUTF(value.c_str());
}

void throw_illegal(JNIEnv* env, const std::exception& ex) {
    jclass cls = env->FindClass("java/lang/IllegalArgumentException");
    if (cls) env->ThrowNew(cls, ex.what());
}

}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeCreate(JNIEnv* env, jobject /* thiz */) {
    try {
        return reinterpret_cast<jlong>(new qforge::Session());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeDestroy(JNIEnv* /* env */, jobject /* thiz */,
                                                     jlong handle) {
    if (handle != 0) {
        delete reinterpret_cast<qforge::Session*>(handle);
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeVersion(JNIEnv* env, jobject /* thiz */, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->version());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeNumQubits(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->num_qubits();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSetNumQubits(JNIEnv* env, jobject, jlong handle,
                                                          jint n) {
    try {
        require_session(handle)->set_num_qubits(n);
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeAddGate(JNIEnv* env, jobject, jlong handle,
                                                     jstring kind, jint column, jint qubit,
                                                     jint qubit2, jint qubit3, jdouble p1,
                                                     jdouble p2, jdouble p3) {
    try {
        return require_session(handle)->add_gate(to_string(env, kind), column, qubit, qubit2, qubit3,
                                                 p1, p2, p3);
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return -1;
    }
}

JNIEXPORT jboolean JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeRemoveGate(JNIEnv* env, jobject, jlong handle,
                                                        jint id) {
    try {
        return require_session(handle)->remove_gate(id) ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return JNI_FALSE;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeClearCircuit(JNIEnv* env, jobject, jlong handle) {
    try {
        require_session(handle)->clear_circuit();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSetGateParams(JNIEnv* env, jobject, jlong handle,
                                                           jint id, jdouble p1, jdouble p2,
                                                           jdouble p3) {
    try {
        require_session(handle)->set_gate_params(id, p1, p2, p3);
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeGateCount(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->gate_count();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeDepth(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->depth();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeNumColumns(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->num_columns();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT jboolean JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeUndo(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->undo() ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return JNI_FALSE;
    }
}

JNIEXPORT jboolean JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeRedo(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->redo() ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return JNI_FALSE;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeCircuitJson(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->circuit_json());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeImportCircuitJson(JNIEnv* env, jobject, jlong handle,
                                                               jstring json) {
    try {
        require_session(handle)->import_circuit_json(to_string(env, json));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeGatesCatalogJson(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->gates_catalog_json());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSetAutoRun(JNIEnv* env, jobject, jlong handle,
                                                        jboolean enabled) {
    try {
        require_session(handle)->set_auto_run(enabled == JNI_TRUE);
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSetInitialState(JNIEnv* env, jobject, jlong handle,
                                                             jstring preset) {
    try {
        require_session(handle)->set_initial_state(to_string(env, preset));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeInitialState(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->initial_state());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSetCollapseOnMeasure(JNIEnv* env, jobject, jlong handle,
                                                                 jboolean collapse) {
    try {
        require_session(handle)->set_collapse_on_measure(collapse == JNI_TRUE);
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeRun(JNIEnv* env, jobject, jlong handle) {
    try {
        require_session(handle)->run();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeStepForward(JNIEnv* env, jobject, jlong handle) {
    try {
        require_session(handle)->step_forward();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeStepBack(JNIEnv* env, jobject, jlong handle) {
    try {
        require_session(handle)->step_back();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeReset(JNIEnv* env, jobject, jlong handle) {
    try {
        require_session(handle)->reset();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSetStep(JNIEnv* env, jobject, jlong handle, jint step) {
    try {
        require_session(handle)->set_step(step);
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeCurrentStep(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->current_step();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeTotalSteps(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->total_steps();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeHighlightColumn(JNIEnv* env, jobject, jlong handle) {
    try {
        return require_session(handle)->highlight_column();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return -1;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeStateJson(JNIEnv* env, jobject, jlong handle,
                                                       jdouble threshold) {
    try {
        return to_jstring(env, require_session(handle)->state_json(threshold));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeQubitViewsJson(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->qubit_views_json());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSampleShotsJson(JNIEnv* env, jobject, jlong handle,
                                                             jint shots) {
    try {
        return to_jstring(env, require_session(handle)->sample_shots_json(shots));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeSweepParamJson(JNIEnv* env, jobject, jlong handle,
                                                            jint opId, jdouble start, jdouble end,
                                                            jint steps) {
    try {
        return to_jstring(env, require_session(handle)->sweep_param_json(opId, start, end, steps));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeExportJson(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->export_json());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeImportJson(JNIEnv* env, jobject, jlong handle,
                                                        jstring json) {
    try {
        require_session(handle)->import_json(to_string(env, json));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeExportQasm(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->export_qasm());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeImportQasm(JNIEnv* env, jobject, jlong handle,
                                                        jstring qasm) {
    try {
        require_session(handle)->import_qasm(to_string(env, qasm));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jint JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeQasmUnsupportedCount(JNIEnv* env, jobject,
                                                                 jlong handle) {
    try {
        return require_session(handle)->qasm_unsupported_count();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return 0;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeExportCode(JNIEnv* env, jobject, jlong handle,
                                                        jstring dialect) {
    try {
        return to_jstring(env, require_session(handle)->export_code(to_string(env, dialect)));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeVqeConfigure(JNIEnv* env, jobject, jlong handle,
                                                          jstring json) {
    try {
        require_session(handle)->vqe_configure(to_string(env, json));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeVqeRun(JNIEnv* env, jobject, jlong handle,
                                                    jint maxIters) {
    try {
        return to_jstring(env, require_session(handle)->vqe_run(maxIters));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeVqeResultJson(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->vqe_result_json());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeVqeOpenCircuit(JNIEnv* env, jobject, jlong handle) {
    try {
        require_session(handle)->vqe_open_circuit();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeQaoaConfigure(JNIEnv* env, jobject, jlong handle,
                                                           jstring json) {
    try {
        require_session(handle)->qaoa_configure(to_string(env, json));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeQaoaRun(JNIEnv* env, jobject, jlong handle,
                                                     jint maxIters) {
    try {
        return to_jstring(env, require_session(handle)->qaoa_run(maxIters));
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeQaoaResultJson(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->qaoa_result_json());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeQaoaOpenCircuit(JNIEnv* env, jobject, jlong handle) {
    try {
        require_session(handle)->qaoa_open_circuit();
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
    }
}

JNIEXPORT jstring JNICALL
Java_dev_meharali_qforge_QForgeSession_nativeDescription(JNIEnv* env, jobject, jlong handle) {
    try {
        return to_jstring(env, require_session(handle)->description());
    } catch (const std::exception& ex) {
        throw_illegal(env, ex);
        return nullptr;
    }
}

}  // extern "C"
