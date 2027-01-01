/************************************************************************************
 * Copyright (c) 2023, xeus-cpp contributors                                        *
 * Copyright (c) 2023, Martin Vassilev                                              *
 *                                                                                  *
 * Distributed under the terms of the BSD 3-Clause License.                         *
 *                                                                                  *
 * The full license is in the file LICENSE, distributed with this software.         *
 ************************************************************************************/

#include <regex>

#include "xeus/xhelper.hpp"
#include "xeus/xsystem.hpp"

#include "xeus-cpp/xbuffer.hpp"
#include "xeus-cpp/xeus_cpp_config.hpp"
#include "xeus-cpp/xinterpreter.hpp"
#include "xeus-cpp/xmagics.hpp"

#include "xinput.hpp"
#include "xinput_validator.hpp"
#include "xinspect.hpp"
#include "xmagics/os.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#ifndef __EMSCRIPTEN__
#include "xmagics/xassist.hpp"
#endif
#include "xparser.hpp"
#include "xsystem.hpp"

using Args = std::vector<const char*>;

Cpp::InterpRef createInterpreter(const Args& ExtraArgs = {})
{
    Args ClangArgs = {/*"-xc++"*/ "-v"};
    std::string resource_dir;
    if (std::find_if(
            ExtraArgs.begin(),
            ExtraArgs.end(),
            [](const std::string& s)
            {
                return s == "-resource-dir";
            }
        )
        == ExtraArgs.end())
    {
        auto Detected = Cpp::DetectResourceDir();
        if (Detected)
        {
            resource_dir = *std::move(Detected);
            ClangArgs.push_back("-resource-dir");
            ClangArgs.push_back(resource_dir.c_str());
        }
        else
        {
            std::cerr << "Failed to detect the resource-dir: " << Detected.message() << "\n";
        }
    }
    std::vector<std::string> CxxSystemIncludes;
    // Without them the interpreter uses its own defaults, as it did when
    // CppInterOp did not report this. Emscripten cannot run the compiler.
    Cpp::DetectSystemCompilerIncludePaths(CxxSystemIncludes).ignore();
    for (const std::string& CxxInclude : CxxSystemIncludes)
    {
        ClangArgs.push_back("-isystem");
        ClangArgs.push_back(CxxInclude.c_str());
    }
    ClangArgs.insert(ClangArgs.end(), ExtraArgs.begin(), ExtraArgs.end());
    // FIXME: We should process the kernel input options and conditionally pass
    // the gpu args here.
    auto Created = Cpp::CreateInterpreter(ClangArgs /*, {"-cuda"}*/);
    if (!Created)
    {
        std::cerr << "cannot create the interpreter: " << Created.message() << "\n";
        return nullptr;
    }
    Cpp::InterpRef res = *Created;

    // clang-repl does not load libomp.so when -fopenmp flag is used
    // we need to explicitly load it
    if (std::find_if(
            ClangArgs.begin(),
            ClangArgs.end(),
            [](const std::string& s)
            {
                return s.find("-fopenmp") == 0;
            }
        )
        != ClangArgs.end())
    {
        Cpp::LoadLibrary("libomp");
    }
    return res;
}

using namespace std::placeholders;

namespace xcpp
{
    struct StreamRedirectRAII {
      std::string &err;
      StreamRedirectRAII(std::string &e) : err(e) {
        Cpp::BeginStdStreamCapture(Cpp::kStdErr);
        Cpp::BeginStdStreamCapture(Cpp::kStdOut);
      }
      ~StreamRedirectRAII() {
        std::string out = Cpp::EndStdStreamCapture();
        err = Cpp::EndStdStreamCapture();
        std::cout << out;
      }
    };

    void interpreter::configure_impl()
    {
        xeus::register_interpreter(this);
    }

    // FIXME: This function should be upstreamed to CppInterOp. See
    // https://github.com/compiler-research/CppInterOp/issues/879
    static std::string get_stdopt()
    {
        switch (Cpp::GetLanguageStandard(nullptr))
        {
            case Cpp::InterpreterLanguageStandard::c89:
                return "c89";
            case Cpp::InterpreterLanguageStandard::c94:
                return "c94";
            case Cpp::InterpreterLanguageStandard::gnu89:
                return "gnu89";
            case Cpp::InterpreterLanguageStandard::c99:
                return "c99";
            case Cpp::InterpreterLanguageStandard::gnu99:
                return "gnu99";
            case Cpp::InterpreterLanguageStandard::c11:
                return "c11";
            case Cpp::InterpreterLanguageStandard::gnu11:
                return "gnu11";
            case Cpp::InterpreterLanguageStandard::c17:
                return "c17";
            case Cpp::InterpreterLanguageStandard::gnu17:
                return "gnu17";
            case Cpp::InterpreterLanguageStandard::c23:
                return "c23";
            case Cpp::InterpreterLanguageStandard::gnu23:
                return "gnu23";
            case Cpp::InterpreterLanguageStandard::c2y:
                return "c2y";
            case Cpp::InterpreterLanguageStandard::gnu2y:
                return "gnu2y";
            case Cpp::InterpreterLanguageStandard::cxx98:
                return "cxx98";
            case Cpp::InterpreterLanguageStandard::gnucxx98:
                return "gnucxx98";
            case Cpp::InterpreterLanguageStandard::cxx11:
                return "cxx11";
            case Cpp::InterpreterLanguageStandard::gnucxx11:
                return "gnucxx11";
            case Cpp::InterpreterLanguageStandard::cxx14:
                return "cxx14";
            case Cpp::InterpreterLanguageStandard::gnucxx14:
                return "gnucxx14";
            case Cpp::InterpreterLanguageStandard::cxx17:
                return "cxx17";
            case Cpp::InterpreterLanguageStandard::gnucxx17:
                return "gnucxx17";
            case Cpp::InterpreterLanguageStandard::cxx20:
                return "cxx20";
            case Cpp::InterpreterLanguageStandard::gnucxx20:
                return "gnucxx20";
            case Cpp::InterpreterLanguageStandard::cxx23:
                return "cxx23";
            case Cpp::InterpreterLanguageStandard::gnucxx23:
                return "gnucxx23";
            case Cpp::InterpreterLanguageStandard::cxx26:
                return "cxx26";
            case Cpp::InterpreterLanguageStandard::gnucxx26:
                return "gnucxx26";
            case Cpp::InterpreterLanguageStandard::opencl10:
                return "opencl10";
            case Cpp::InterpreterLanguageStandard::opencl11:
                return "opencl11";
            case Cpp::InterpreterLanguageStandard::opencl12:
                return "opencl12";
            case Cpp::InterpreterLanguageStandard::opencl20:
                return "opencl20";
            case Cpp::InterpreterLanguageStandard::opencl30:
                return "opencl30";
            case Cpp::InterpreterLanguageStandard::openclcpp10:
                return "openclcpp10";
            case Cpp::InterpreterLanguageStandard::openclcpp2021:
                return "openclcpp2021";
            case Cpp::InterpreterLanguageStandard::hlsl:
                return "hlsl";
            case Cpp::InterpreterLanguageStandard::hlsl2015:
                return "hlsl2015";
            case Cpp::InterpreterLanguageStandard::hlsl2016:
                return "hlsl2016";
            case Cpp::InterpreterLanguageStandard::hlsl2017:
                return "hlsl2017";
            case Cpp::InterpreterLanguageStandard::hlsl2018:
                return "hlsl2018";
            case Cpp::InterpreterLanguageStandard::hlsl2021:
                return "hlsl2021";
            case Cpp::InterpreterLanguageStandard::hlsl202x:
                return "hlsl202x";
            case Cpp::InterpreterLanguageStandard::hlsl202y:
                return "hlsl202y";
            case Cpp::InterpreterLanguageStandard::lang_unspecified:
                return "lang_unspecified";
        }

        return "unknown";
    }

    // FIXME: This function should be upstreamed to CppInterOp. See
    // https://github.com/compiler-research/CppInterOp/issues/879
    static std::string get_language()
    {
        switch (Cpp::GetLanguage(nullptr))
        {
            case Cpp::InterpreterLanguage::Unknown:
                return "Unknown";
            case Cpp::InterpreterLanguage::Asm:
                return "Asm";
            case Cpp::InterpreterLanguage::CIR:
                return "CIR";
            case Cpp::InterpreterLanguage::LLVM_IR:
                return "LLVM_IR";
            case Cpp::InterpreterLanguage::C:
                return "C";
            case Cpp::InterpreterLanguage::CPlusPlus:
                return "C++";
            case Cpp::InterpreterLanguage::ObjC:
                return "ObjC";
            case Cpp::InterpreterLanguage::ObjCPlusPlus:
                return "ObjC++";
            case Cpp::InterpreterLanguage::OpenCL:
                return "OpenCL";
            case Cpp::InterpreterLanguage::OpenCLCXX:
                return "OpenCLCXX";
            case Cpp::InterpreterLanguage::CUDA:
                return "CUDA";
            case Cpp::InterpreterLanguage::HIP:
                return "HIP";
            case Cpp::InterpreterLanguage::HLSL:
                return "HLSL";
        }

        return "unknown";
    }

    class SilentStreamRedirectRAII
    {
    public:

        explicit SilentStreamRedirectRAII(bool silent)
            : m_silent(silent)
            , m_old_cout(silent ? std::cout.rdbuf() : nullptr)
            , m_old_cerr(silent ? std::cerr.rdbuf() : nullptr)
        {
            if (m_silent)
            {
                std::cout.rdbuf(&m_null);
                std::cerr.rdbuf(&m_null);
            }
        }

        ~SilentStreamRedirectRAII() noexcept
        {
            if (m_silent)
            {
                std::cout.rdbuf(m_old_cout);
                std::cerr.rdbuf(m_old_cerr);
            }
        }

        SilentStreamRedirectRAII(const SilentStreamRedirectRAII&) = delete;
        SilentStreamRedirectRAII& operator=(const SilentStreamRedirectRAII&) = delete;
        SilentStreamRedirectRAII(SilentStreamRedirectRAII&&) = delete;
        SilentStreamRedirectRAII& operator=(SilentStreamRedirectRAII&&) = delete;

    private:

        bool m_silent;
        xnull m_null;

        std::streambuf* m_old_cout;
        std::streambuf* m_old_cerr;
    };

    interpreter::interpreter(int argc, const char* const* argv) :
        xmagics()
        , p_cout_strbuf(nullptr)
        , p_cerr_strbuf(nullptr)
        , m_cout_buffer(std::bind(&interpreter::publish_stdout, this, _1))
        , m_cerr_buffer(std::bind(&interpreter::publish_stderr, this, _1))
    {
        //NOLINTNEXTLINE (cppcoreguidelines-pro-bounds-pointer-arithmetic)
        createInterpreter(Args(argv ? argv + 1 : argv, argv + argc));
        m_version = get_stdopt();
        m_language = get_language();
        redirect_output();
        init_preamble();
        init_magic();
    }

    interpreter::~interpreter()
    {
        restore_output();
    }

    void interpreter::execute_request_impl(
        send_reply_callback cb,
        int /*execution_count*/,
        const std::string& code,
        xeus::execute_request_config config,
        nl::json /*user_expressions*/
    )
    {
        nl::json kernel_res;


        auto input_guard = input_redirection(config.allow_stdin);

        // Check for magics
        for (auto& pre : preamble_manager.preamble)
        {
            if (pre.second.is_match(code))
            {
                pre.second.apply(code, kernel_res);
                cb(kernel_res);
                return;
            }
        }

        auto errorlevel = 0;
        std::string ename;
        std::string evalue;
        bool compilation_result = false;

        // If silent is set to true, temporarily dismiss all std::cerr and
        // std::cout outputs resulting from `process_code`.
        SilentStreamRedirectRAII silent_guard(config.silent);

        std::string err;
        // CppInterOp returns the errors instead of printing them.
        std::string diagnostics;

        // Attempt normal evaluation
        try
        {
            StreamRedirectRAII R(err);
            auto Processed = Cpp::Process(code.c_str());
            compilation_result = !Processed.ok();
            if (compilation_result)
            {
                diagnostics = Processed.message() + "\n";
            }
        }
        catch (std::exception& e)
        {
            errorlevel = 1;
            ename = "Standard Exception: ";
            evalue = e.what();
        }
        catch (...)
        {
            errorlevel = 1;
            ename = "Error: ";
        }

        if (compilation_result)
        {
            err += diagnostics;
            errorlevel = 1;
            ename = "Error: ";
            evalue = "Compilation error! " + err;
            std::cerr << err;
        }

        // Flush streams
        std::cout << std::flush;
        std::cerr << std::flush;

        // Depending of error level, publish execution result or execution
        // error, and compose execute_reply message.
        if (errorlevel)
        {
            // Classic Notebook does not make use of the "evalue" or "ename"
            // fields, and only displays the traceback.
            //
            // JupyterLab displays the "{ename}: {evalue}" if the traceback is
            // empty.
            if (evalue.size() < 4) {
                ename = " ";
            }
            std::vector<std::string> traceback({ename  + evalue});
            if (!config.silent)
            {
                publish_execution_error(ename, evalue, traceback);
            }

            // Compose execute_reply message.
            kernel_res = xeus::create_error_reply(ename, evalue, traceback);
        }
        else
        {
            /*
                // Publish a mime bundle for the last return value if
                // the semicolon was omitted.
                if (!config.silent && output.hasValue() && trim(code).back() != ';')
                {
                    nl::json pub_data = mime_repr(output);
                    publish_execution_result(execution_counter, std::move(pub_data), nl::json::object());
                }
                */
            // Compose execute_reply message.
            kernel_res = xeus::create_successful_reply();
        }
        cb(kernel_res);
    }

    nl::json interpreter::complete_request_impl(const std::string& code, int cursor_pos)
    {
        std::vector<std::string> results;

        // split the input to have only the word in the back of the cursor
        std::string delims = " \t\n`!@#$^&*()=+[{]}\\|;:\'\",<>?.";
        std::size_t _cursor_pos = cursor_pos;
        auto text = split_line(code, delims, _cursor_pos);
        std::string to_complete = text.back().c_str();

        // A failed completion offers no matches, as before.
        Cpp::CodeComplete(results, code.c_str(), 1, _cursor_pos + 1).ignore();

        return xeus::create_complete_reply(results /*matches*/,
            cursor_pos - to_complete.length() /*cursor_start*/,
            cursor_pos /*cursor_end*/
        );
    }

    nl::json interpreter::inspect_request_impl(const std::string& code, int cursor_pos, int /*detail_level*/)
    {
        std::regex re(R"((\w*(?:\:{2}|\<.*\>|\(.*\)|\[.*\])?)(\.?)*$)");

        std::smatch inspect_request;
        std::string sub_code = code.substr(0, cursor_pos);
        if (std::regex_search(sub_code, inspect_request, re))
        {
            std::string result = inspect(inspect_request[0]);
            if (result.empty())
            {
                return xeus::create_inspect_reply(false);
            }
            return xeus::create_inspect_reply(true, build_inspect_data(result));
        }
        return xeus::create_inspect_reply(false);
    }

    nl::json interpreter::is_complete_request_impl(const std::string& code)
    {
        xinput_validator v;
        std::string res = to_string(v.validate(code));
        return xeus::create_is_complete_reply(res, v.get_expected_indent());
    }

    nl::json interpreter::kernel_info_request_impl()
    {
        /* The jupyter-console banner for xeus-cpp is the following:
          __  _____ _   _ ___
          \ \/ / _ \ | | / __|
           >  <  __/ |_| \__ \
          /_/\_\___|\__,_|___/

          xeus-cpp: a C++ Jupyter kernel based on Clang
        */

        std::string banner = ""
                             "  __  _____ _   _ ___\n"
                             "  \\ \\/ / _ \\ | | / __|\n"
                             "   >  <  __/ |_| \\__ \\\n"
                             "  /_/\\_\\___|\\__,_|___/\n"
                             "\n"
                             "  xeus-cpp: a C++ Jupyter kernel - based on Clang-repl\n";
        nl::json help_links = nl::json::array();
        help_links.push_back({{"text", "Xeus-cpp Reference"}, {"url", "https://xeus-cpp.readthedocs.io"}});
        return xeus::create_info_reply(
            "xeus-cpp",
            XEUS_CPP_VERSION,
            m_language,
            m_version,
            "text/x-c++src",
            ".cpp",
            "",
            std::string("text/x-c++src"),
            "",
            banner,
            help_links
        );
    }

    nl::json interpreter::shutdown_request_impl(bool /*restart*/)
    {
        return xeus::create_shutdown_reply(false);
    }

    nl::json interpreter::interrupt_request_impl()
    {
        return xeus::create_interrupt_reply();
    }

    void interpreter::redirect_output()
    {
        p_cout_strbuf = std::cout.rdbuf();
        p_cerr_strbuf = std::cerr.rdbuf();

        std::cout.rdbuf(&m_cout_buffer);
        std::cerr.rdbuf(&m_cerr_buffer);
    }

    void interpreter::restore_output()
    {
        std::cout.rdbuf(p_cout_strbuf);
        std::cerr.rdbuf(p_cerr_strbuf);
    }

    void interpreter::publish_stdout(const std::string& s)
    {
        publish_stream("stdout", s);
    }

    void interpreter::publish_stderr(const std::string& s)
    {
        publish_stream("stderr", s);
    }

    void interpreter::init_preamble()
    {
        //NOLINTBEGIN(cppcoreguidelines-owning-memory)
        preamble_manager.register_preamble("introspection", std::make_unique<xintrospection>());
        preamble_manager.register_preamble("magics", std::make_unique<xmagics_manager>());
        preamble_manager.register_preamble("shell", std::make_unique<xsystem>());
        //NOLINTEND(cppcoreguidelines-owning-memory)
    }

    void interpreter::init_magic()
    {
        // preamble_manager["magics"].get_cast<xmagics_manager>().register_magic("executable",
        // executable(m_interpreter));
        // preamble_manager["magics"].get_cast<xmagics_manager>().register_magic("timeit",
        // timeit(&m_interpreter));
        // preamble_manager["magics"].get_cast<xmagics_manager>().register_magic("python", pythonexec());
        preamble_manager["magics"].get_cast<xmagics_manager>().register_magic("file", writefile());
#ifndef __EMSCRIPTEN__
        preamble_manager["magics"].get_cast<xmagics_manager>().register_magic("xassist", xassist());
#endif
    }
}
