// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#pragma once

// Private to the engine: what Cs_Runtime, Cs_Script, the host, the compiler and the table share.

#include "scripting/Cs_Runtime.hpp"
#include "scripting/Cs_Tools.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <future>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <glm/gtc/quaternion.hpp>

namespace engine
{

    /// One value for everything that crosses between C++ and C#: Value.cs has the same.
    struct Cs_Value
    {
        std::int32_t kind  = 0;                         // the order of Script_Field::Kind
        std::int32_t count = 0;                         // bytes of a text
        union { float v[4]; double number; std::int64_t whole; std::uint32_t entity; };
        const void * data  = nullptr;                   // the text

        Cs_Value () : v{ 0.f, 0.f, 0.f, 0.f } {}
    };

    static_assert(sizeof(Cs_Value) == 32 && offsetof(Cs_Value, v) == 8 && offsetof(Cs_Value, data) == 24);
    static_assert(offsetof(glm::quat, x) == 0 && offsetof(glm::quat, w) == 12);        // as in Quaternion.cs

    /// The methods that C++ calls: the order of Class_Info.Methods.
    enum class Cs_Method { awake, on_enable, start, update, late_update, on_disable, on_destroy };

    /// What C# offers: the methods of Host.cs.
    struct Cs_Api
    {
        int  (* init)      (void * const * table, int size);
        int  (* load)      (const void * dll, int dll_size, const void * pdb, int pdb_size, const char * root, int root_size, Cs_Value * description);
        void (* unload)    (int assembly);
        int  (* create)    (int assembly, const char * key, int key_size, std::uint32_t entity, int * methods);
        void (* release)   (int handle);
        int  (* call)      (int handle, int method);
        void (* tick)      (float delta_time, float time, int frame);
        int  (* get_field) (int handle, const char * name, int name_size, Cs_Value * value);
        int  (* set_field) (int handle, const char * name, int name_size, const Cs_Value * value);
    };

    /// Starts .NET, once in the life of the program. Throws std::runtime_error with the reason.
    const Cs_Api & start_dotnet (const std::filesystem::path & root, const std::filesystem::path & scripting);

    /// What a compilation says.
    struct Cs_Build
    {
        bool                            ok = false;     // csharp/bin/Scripts.dll is of these files
        std::vector< Compiler_Message > messages;
    };

    /// Compiles the files into <project>/.genesis/csharp/bin/Scripts.dll, or does nothing if it is up to date.
    /// It can be called from another thread.
    Cs_Build compile_scripts (const std::filesystem::path & dotnet, const std::filesystem::path & project,
                              const std::filesystem::path & scripting, const std::vector< std::filesystem::path > & sources,
                              const std::string & assets);

    /// Each .cs file of the assets, with what changes when it is written.
    using Cs_Stamps = std::map< std::string, std::pair< std::uintmax_t, std::filesystem::file_time_type > >;

    struct Cs_Class
    {
        std::string                 key;                // its whole name
        std::string                 problem;
        std::vector< Script_Field > fields;
    };

    struct Cs_Runtime::State
    {
        std::string           assets;                   // absolute, with '/' at the end
        std::filesystem::path project;                  // the folder above the assets
        std::filesystem::path scripting;                // csharp/Genesis.Scripting.dll

        Registry * registry = nullptr;
        Scene    * scene    = nullptr;

        const Cs_Api * api        = nullptr;            // null until .NET starts
        int            assembly   = 0;
        unsigned       generation = 0;

        std::map< std::string, std::vector< Cs_Class > > classes;       // by their short name

        bool        needed = false;                     // .NET has been asked for
        bool        failed = false;                     // the last compilation
        std::string unavailable;                        // why C# cannot run here
        bool        no_dotnet = false;

        Cs_Stamps               built;                  // of the last compilation
        Cs_Stamps               seen;                   // in the last look
        bool                    has_built = false;
        std::future< Cs_Build > building;

        std::vector< Compiler_Message > messages;       // of the last compilation
        std::set< std::string >         said;           // the errors of scripts already in the console
        std::string                     last_error;     // what C# said
        std::function< void (const std::vector< std::string > &) > forget;

        float time  = 0.f;
        float step  = 0.f;                              // of the last frame
        int   frame = 0;
        int   objects = 0;

        std::map< std::string, Cs_Runtime::Cost > costs;
        std::map< std::string, float >            spent;

        /// Compiles now if nothing has been yet, and waits for what is being compiled then.
        void require ();

        const Cs_Class * find_class (const std::string & file);
    };

    /// The runtime that the functions of the table work on, while C# runs for it.
    struct Cs_Scope
    {
        Cs_Runtime::State * before;

        explicit Cs_Scope (Cs_Runtime::State & state);
       ~Cs_Scope ();
    };

    /// The table that C# receives, in the order of Native.g.cs.
    std::vector< void * > make_native_table ();

}
