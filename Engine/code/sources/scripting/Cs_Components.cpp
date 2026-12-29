// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// The components as C# sees them: the functions that read and write their fields through the reflect of
// each type, and the classes of C# that are written from the same reflect.

#include "Cs_Table.hpp"

#include "../scene/Json_Archive.hpp"

#include "core/Platform.hpp"
#include "editor/Asset_List.hpp"
#include "resources/Resource_Manager.hpp"
#include "scene/Type_Registry.hpp"
#include "systems/Script_System.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace engine
{

    namespace
    {

        using Kind = Script_Field::Kind;

        /// Reads or writes one field of a reflect by its name, or all of them.
        class Cs_Archive final : public Archive
        {
        public:

            enum class Mode
            {
                get,                // `value` is the field called `wanted`
                set,                // the field takes `value`
                collect,            // every field goes to `all`
                assign              // the ones in `all` are taken
            };

            Mode         mode;
            std::string  wanted;
            Script_Value value;
            std::vector< std::pair< std::string, Script_Value > > all;
            bool         found = false;

            Resource_Manager * resources = nullptr;

            explicit Cs_Archive (Mode given_mode, std::string given_wanted = {})
            :
                mode  (given_mode),
                wanted(std::move(given_wanted))
            {
            }

        public:

            void field (const char * name, bool & target) override
            {
                visit (name, [&] { return Script_Value{ target }; }, [&] (const Script_Value & given) { target = take< bool >(name, given); });
            }

            void field (const char * name, int & target) override
            {
                visit (name, [&] { return Script_Value{ std::int64_t(target) }; },
                             [&] (const Script_Value & given) { target = int(take< std::int64_t >(name, given)); });
            }

            void field (const char * name, float & target) override
            {
                visit (name, [&] { return Script_Value{ double(target) }; }, [&] (const Script_Value & given) { target = float(take< double >(name, given)); });
            }

            void field (const char * name, std::string & target) override { plain (name, target); }
            void field (const char * name, glm::vec2   & target) override { plain (name, target); }
            void field (const char * name, glm::vec3   & target) override { plain (name, target); }
            void field (const char * name, glm::quat   & target) override { plain (name, target); }

            void field (const char * name, std::vector< glm::vec3 > & target) override { plain (name, target); }

            void field (const char * , Curve    & ) override {}            // not there for scripts yet
            void field (const char * , Gradient & ) override {}

            void field (const char * name, std::shared_ptr< Mesh     > & target) override { resource (name, target); }
            void field (const char * name, std::shared_ptr< Material > & target) override { resource (name, target); }
            void field (const char * name, std::shared_ptr< Model    > & target) override { resource (name, target); }
            void field (const char * name, std::shared_ptr< Sound    > & target) override { resource (name, target); }
            void field (const char * name, std::shared_ptr< Shader   > & target) override { resource (name, target); }
            void field (const char * name, std::shared_ptr< Font     > & target) override { resource (name, target); }
            void field (const char * name, std::shared_ptr< Animation_Graph > & target) override { resource (name, target); }

            void field (const char * name, std::shared_ptr< Texture > & target, Texture_Use use) override
            {
                resource (name, target, [use] (Json_Reader & reader, const char * key, std::shared_ptr< Texture > & into) { reader.field (key, into, use); });
            }

            void entity (const char * name, Entity & target) override
            {
                visit (name, [&] { return Script_Value{ Script_Link{ target } }; },
                             [&] (const Script_Value & given) { target = take< Script_Link >(name, given).entity; });
            }

            /// A choice crosses as its number: the enum of C# has the same order.
            void choice (const char * name, int & target, const std::vector< const char * > & options) override
            {
                visit (name, [&] { return Script_Value{ std::int64_t(target) }; }, [&] (const Script_Value & given)
                {
                    const std::int64_t chosen = take< std::int64_t >(name, given);
                    if (chosen >= 0 && chosen < std::int64_t(options.size ())) target = int(chosen);
                });
            }

        private:

            template< typename Get, typename Set >
            void visit (const char * name, Get && get, Set && set)
            {
                switch (mode)
                {
                    case Mode::get:     if (!found && wanted == name) { found = true; value = get (); } break;
                    case Mode::set:     if (!found && wanted == name) { found = true; set (value);    } break;
                    case Mode::collect: all.emplace_back (name, get ());                                break;
                    case Mode::assign:

                        for (const auto & [key, given] : all) if (key == name) set (given);
                        break;
                }
            }

            template< typename T >
            static T take (const char * name, const Script_Value & given)
            {
                if (const T * held = std::get_if< T >(&given)) return *held;

                // A number can arrive whole, and a whole one as a number.
                if constexpr (std::is_same_v< T, double >)
                {
                    if (const std::int64_t * whole = std::get_if< std::int64_t >(&given)) return double(*whole);
                }

                if constexpr (std::is_same_v< T, std::int64_t >)
                {
                    if (const double * number = std::get_if< double >(&given)) return std::llround (*number);
                }

                throw std::runtime_error ("'" + std::string(name) + "' is of another type");
            }

            template< typename T >
            void plain (const char * name, T & target)
            {
                visit (name, [&] { return Script_Value{ target }; }, [&] (const Script_Value & given) { target = take< T >(name, given); });
            }

            /// Assets are their paths, or their names, as in the files of scenes.
            template< typename Resource, typename Read >
            void resource (const char * name, std::shared_ptr< Resource > & target, Read && read)
            {
                visit (name, [&] { return Script_Value{ target && resources ? resources->name_of (*target) : std::string{} }; },
                             [&] (const Script_Value & given)
                             {
                                 const std::string key = take< std::string >(name, given);

                                 if (key.empty ()) { target.reset (); return; }

                                 const Json  one = { { name, key } };
                                 Json_Reader reader (one, resources);

                                 read (reader, name, target);
                             });
            }

            template< typename Resource >
            void resource (const char * name, std::shared_ptr< Resource > & target)
            {
                resource (name, target, [] (Json_Reader & reader, const char * key, std::shared_ptr< Resource > & into) { reader.field (key, into); });
            }

        };

        // --------------------------------------------------------------------
        // The functions of the table

        std::string text_of (const char * text, int size) { return std::string(text, std::size_t(size)); }

        const Type_Registry::Component_Type & type_of (const char * name, int size)
        {
            const Cs_Runtime::State & state = cs_state ();
            const std::string         wanted = text_of (name, size);

            const auto * type = state.types ? state.types->find_component (wanted) : nullptr;

            if (!type) throw std::runtime_error ("there is no component '" + wanted + "'");

            return *type;
        }

        int has_component (Entity entity, const char * name, int size)
        {
            if (!cs_registry ().valid (entity)) return 1;

            return type_of (name, size).has (cs_registry (), entity) ? 0 : 2;
        }

        int add_component (Entity entity, const char * name, int size)
        {
            if (!cs_registry ().valid (entity)) return 1;

            type_of (name, size).add (cs_registry (), entity);
            return 0;
        }

        int remove_component (Entity entity, const char * name, int size)
        {
            Cs_Runtime::State & state = cs_state ();
            Registry          & registry = cs_registry ();

            if (!registry.valid (entity)) return 0;

            const auto & type = type_of (name, size);

            // At the end of the pass, as in Unity: who has it in this frame still finds it.
            if (state.scripts) state.scripts->request_later ([&registry, &type, entity] { if (registry.valid (entity)) type.remove (registry, entity); });

            return 0;
        }

        int access_field (Entity entity, const char * component, int component_size, const char * name, int name_size, Cs_Archive & archive)
        {
            Registry & registry = cs_registry ();

            if (!registry.valid (entity)) return 1;

            const auto & type = type_of (component, component_size);

            if (!type.has (registry, entity)) return 2;

            archive.wanted    = text_of (name, name_size);
            archive.resources = cs_state ().resources;

            type.visit (registry, entity, archive);
            if (!archive.found && type.state) type.state (registry, entity, archive);

            if (!archive.found) throw std::runtime_error (type.name + " has nothing called '" + archive.wanted + "'");

            return 0;
        }

        int get_component (Entity entity, const char * component, int component_size, const char * name, int name_size, Cs_Value * value)
        {
            Cs_Archive archive (Cs_Archive::Mode::get);

            const int status = access_field (entity, component, component_size, name, name_size, archive);

            if (status == 0)
            {
                Script_Value & kept = cs_state ().answer;           // the text is in it until the next one
                kept   = std::move(archive.value);
                *value = to_cs (kept);
            }

            return status;
        }

        int set_component (Entity entity, const char * component, int component_size, const char * name, int name_size, const Cs_Value * value)
        {
            Cs_Archive archive (Cs_Archive::Mode::set);
            archive.value = from_cs (*value);

            return access_field (entity, component, component_size, name, name_size, archive);
        }

        // --------------------------------------------------------------------
        // The classes of C#

        struct Member
        {
            std::string name;
            Kind        kind;
            std::string type;                           // of an asset
            std::vector< std::string > options;         // of a choice
        };

        /// Notes the names and the types that a reflect has.
        class Cs_Lister final : public Archive
        {
        public:

            std::vector< Member > members;

            void add (const char * name, Kind kind, std::string type = {}, std::vector< std::string > options = {})
            {
                members.push_back ({ name, kind, std::move(type), std::move(options) });
            }

            void field (const char * name, bool        & ) override { add (name, Kind::toggle); }
            void field (const char * name, int         & ) override { add (name, Kind::whole ); }
            void field (const char * name, float       & ) override { add (name, Kind::number); }
            void field (const char * name, std::string & ) override { add (name, Kind::text  ); }
            void field (const char * name, glm::vec2   & ) override { add (name, Kind::vec2  ); }
            void field (const char * name, glm::vec3   & ) override { add (name, Kind::vec3  ); }
            void field (const char * name, glm::quat   & ) override { add (name, Kind::rotation); }

            void field (const char * , std::vector< glm::vec3 > & ) override {}
            void field (const char * , Curve    & ) override {}
            void field (const char * , Gradient & ) override {}

            void field (const char * name, std::shared_ptr< Mesh     > & ) override { add (name, Kind::asset, "Mesh");          }
            void field (const char * name, std::shared_ptr< Material > & ) override { add (name, Kind::asset, "Material");      }
            void field (const char * name, std::shared_ptr< Model    > & ) override { add (name, Kind::asset, "Model");         }
            void field (const char * name, std::shared_ptr< Sound    > & ) override { add (name, Kind::asset, "AudioClip");     }
            void field (const char * name, std::shared_ptr< Shader   > & ) override { add (name, Kind::asset, "Shader");        }
            void field (const char * name, std::shared_ptr< Font     > & ) override { add (name, Kind::asset, "Font");          }
            void field (const char * name, std::shared_ptr< Animation_Graph > & ) override { add (name, Kind::asset, "AnimationGraph"); }
            void field (const char * name, std::shared_ptr< Texture  > & , Texture_Use ) override { add (name, Kind::asset, "Texture"); }

            void entity (const char * name, Entity & ) override { add (name, Kind::object); }
            void color  (const char * name, glm::vec3 & ) override { add (name, Kind::color); }

            void choice (const char * name, int & , const std::vector< const char * > & options) override
            {
                add (name, Kind::choice, {}, { options.begin (), options.end () });
            }

        };

        /// "is_kinematic" is "isKinematic", and "Rigid Body" with `capital` is "RigidBody".
        std::string camel (const std::string & name, bool capital)
        {
            std::string result;
            bool        next = capital;

            for (const char c : name)
            {
                if (c == '_' || c == ' ' || c == '-') { next = true; continue; }

                result += next && c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
                next = false;
            }

            return result;
        }

        /// The names of Unity, where the rule does not give them.
        const std::map< std::string, std::string > unity_names
        {
            { "Rigid_Body",            "Rigidbody"           },
            { "Environment",           "EnvironmentSettings" },      // System.Environment is taken
            { "Character",             "CharacterController" },
            { "Particle_Emitter",      "ParticleSystem"      },
            { "Camera.fov_degrees",    "fieldOfView"         },
            { "Camera.near_plane",     "nearClipPlane"       },
            { "Camera.far_plane",      "farClipPlane"        },
            { "Light.radius",          "range"               },
            { "Box_Collider.offset",   "center"              },
            { "Shape_Collider.offset", "center"              },
            { "Rigid_Body.restitution", "bounciness"         },
            { "Rigid_Body.damping",    "linearDamping"       },
            { "Audio_Source.sound",    "clip"                },
            { "Character.step_height", "stepOffset"          },
            { "Character.max_slope",   "slopeLimit"          },
        };

        /// What IntelliSense says of each field. Those of the game, and new ones, say their name.
        const std::map< std::string, const char * > descriptions
        {
            { "Velocity.linear", "Units per second." }, { "Velocity.angular", "Radians per second around each axis." },
            { "Mesh_Renderer.mesh", "The shape that is drawn." }, { "Mesh_Renderer.material", "How it looks." }, { "Mesh_Renderer.visible", "False: not drawn." },
            { "Animator.model", "The glTF file with the skeleton and the clips." }, { "Animator.graph", "The animation graph, if it has one." },
            { "Animator.clip", "The clip that plays without a graph." }, { "Animator.speed", "1 is the speed of the file." },
            { "Animator.fade_seconds", "Seconds to go from one clip to the next." }, { "Animator.look_at", "What the head looks at." },
            { "Animator.left_hand", "What the left hand reaches for." }, { "Animator.right_hand", "What the right hand reaches for." },
            { "Animator.ik_weight", "How much inverse kinematics counts, from 0 to 1." },
            { "Audio_Source.sound", "The file that it plays." }, { "Audio_Source.volume", "From 0 to 1." }, { "Audio_Source.pitch", "1 is the pitch of the file." },
            { "Audio_Source.in_world", "Heard from where the object is." }, { "Audio_Source.radius", "Distance at which it is no longer heard." },
            { "Particle_Emitter.rate", "Particles per second." }, { "Particle_Emitter.burst", "Particles all at once, at the start." },
            { "Particle_Emitter.lifetime", "Seconds that each one lasts." }, { "Particle_Emitter.speed", "Units per second at the start." },
            { "Particle_Emitter.spread", "Degrees that they open around the top of the object." }, { "Particle_Emitter.radius", "Radius of where they are born." },
            { "Particle_Emitter.gravity", "How much they fall." }, { "Particle_Emitter.drag", "How fast they slow down." },
            { "Particle_Emitter.opacity", "From 0 to 1." }, { "Particle_Emitter.brightness", "Multiplies the colour." },
            { "Particle_Emitter.glow", "They add light instead of covering." }, { "Particle_Emitter.destroy_when_done", "The object goes away with the last one." },
            { "Camera.fov_degrees", "Vertical angle of view, in degrees." }, { "Camera.near_plane", "What is closer is not seen." },
            { "Camera.far_plane", "What is farther is not seen." }, { "Camera.active", "Whether the game is seen through this one." },
            { "Light.color", "Colour of the light." }, { "Light.intensity", "How strong it is." }, { "Light.radius", "Distance that it reaches." },
            { "Directional_Light.color", "Colour of the light." }, { "Directional_Light.intensity", "How strong it is." },
            { "Environment.physical_sky", "A sky computed from the sun." }, { "Environment.sky_brightness", "Multiplies the sky." },
            { "Environment.sky_color", "Light that comes from above." }, { "Environment.ground_color", "Light that comes from below." },
            { "Environment.ambient", "Strength of the light of around." }, { "Environment.exposure", "Brightness of the image." },
            { "Environment.bloom", "Glow of what is very bright." }, { "Environment.shadows", "Whether there are shadows." },
            { "Environment.shadow_distance", "How far shadows are drawn." }, { "Environment.occlusion", "Darker corners." },
            { "Environment.occlusion_radius", "Size of the corners that darken." }, { "Environment.occlusion_strength", "How much they darken." },
            { "Environment.fog", "Whether there is fog." }, { "Environment.fog_start", "Distance where the fog begins." },
            { "Environment.fog_end", "Distance where all is fog." }, { "Environment.fog_color", "Colour of the fog." },
            { "Environment.clear_color", "Colour behind everything, without a sky." },
            { "Box_Collider.half_extents", "Half the size of the box. Unity's size is twice this." }, { "Box_Collider.offset", "Centre, from the object." },
            { "Box_Collider.is_trigger", "Nothing hits it; it tells what goes through." }, { "Box_Collider.is_static", "It never moves." },
            { "Box_Collider.layer", "Collision layer, by number." },
            { "Shape_Collider.shape", "Sphere, capsule, cylinder, hull or mesh." }, { "Shape_Collider.radius", "Radius of the sphere, capsule or cylinder." },
            { "Shape_Collider.height", "Height of the capsule or cylinder." }, { "Shape_Collider.offset", "Centre, from the object." },
            { "Shape_Collider.mesh", "Mesh of a hull or mesh shape." }, { "Shape_Collider.is_trigger", "Nothing hits it; it tells what goes through." },
            { "Shape_Collider.layer", "Collision layer, by number." },
            { "Rigid_Body.mass", "Kilograms." }, { "Rigid_Body.friction", "How much it grips." }, { "Rigid_Body.restitution", "How much it bounces." },
            { "Rigid_Body.is_kinematic", "Moved by its Transform, not by forces." }, { "Rigid_Body.damping", "How fast it slows down." },
            { "Rigid_Body.is_upright", "It never tips over." }, { "Rigid_Body.is_fast", "Fast and small: it does not go through walls." },
            { "Joint.type", "Fixed, ball, hinge, slider or spring." }, { "Joint.other", "What it is joined to; null is the world." },
            { "Joint.anchor", "Point of the joint, from the object." }, { "Joint.axis", "Axis of a hinge or slider." },
            { "Joint.has_limits", "Whether min and max count." }, { "Joint.min", "Lower limit: degrees or units." }, { "Joint.max", "Upper limit: degrees or units." },
            { "Joint.motor_speed", "Speed that the motor wants." }, { "Joint.motor_force", "Force of the motor; 0 is off." },
            { "Joint.stiffness", "Of a spring." }, { "Joint.damping", "Of a spring." }, { "Joint.break_force", "Force that breaks it; 0 never." },
            { "Joint.collide", "Whether the two bodies hit each other." },
            { "Character.radius", "Radius of its capsule." }, { "Character.height", "Height of its capsule." },
            { "Character.step_height", "Highest step that it climbs." }, { "Character.max_slope", "Steepest floor that it walks on, in degrees." },
            { "Character.gravity", "Multiplies gravity." }, { "Character.push_force", "How hard it pushes bodies." }, { "Character.layer", "Collision layer, by number." },
            { "Character.velocity", "What it wants to do, units per second. Write it every frame; gravity is added to y." },
            { "Character.is_grounded", "Standing on something." }, { "Character.ground_normal", "Normal of the floor under it." },
            { "Character.ground", "What it stands on." }, { "Character.landing_speed", "Speed of the fall that has just ended." },
            { "Ui_Canvas.reference", "Size that the layout is made for." }, { "Ui_Canvas.order", "Higher ones are drawn on top." },
            { "Ui_Canvas.visible", "False: not drawn." }, { "Ui_Canvas.menu", "While it is seen it has the keyboard and the gamepad." },
            { "Ui_Canvas.scaling", "How it grows with the window." }, { "Ui_Canvas.match", "Between width (0) and height (1) with Mix." },
            { "Ui_Canvas.safe_area", "Keeps away from the edges of a TV or a phone." },
            { "Ui_Element.anchor_min", "Anchor of its lower corner, from 0 to 1 of the parent." }, { "Ui_Element.anchor_max", "Anchor of its upper corner." },
            { "Ui_Element.pivot", "Point of itself that goes to the anchor." }, { "Ui_Element.position", "From the anchor." },
            { "Ui_Element.size", "Size, or what is added to the anchors." }, { "Ui_Element.opacity", "From 0 to 1, also of what is inside." },
            { "Ui_Element.order", "Higher ones are drawn on top." }, { "Ui_Element.visible", "False: not drawn." },
            { "Ui_Image.texture", "The picture; none is a plain colour." }, { "Ui_Image.color", "Colour, or tint of the picture." },
            { "Ui_Image.gradient", "From color to colorEnd." }, { "Ui_Image.color_end", "Second colour of the gradient." },
            { "Ui_Image.opacity", "From 0 to 1." }, { "Ui_Image.rounding", "Radius of the corners." }, { "Ui_Image.border", "Width of the border." },
            { "Ui_Image.border_color", "Colour of the border." }, { "Ui_Image.keep_aspect", "The picture is not stretched." },
            { "Ui_Image.slice", "Margin that is not stretched, for panels." },
            { "Ui_Text.text", "What it says." }, { "Ui_Text.font", "TrueType file." }, { "Ui_Text.size", "Height of the letters." },
            { "Ui_Text.color", "Colour of the letters." }, { "Ui_Text.alignment", "0 left or top, 1 right or bottom." },
            { "Ui_Text.wrap", "Goes to another line when it does not fit." }, { "Ui_Text.outline", "Width of the outline." },
            { "Ui_Text.outline_color", "Colour of the outline." },
            { "Ui_Bar.value", "From 0 to 1." }, { "Ui_Bar.color", "Colour of the fill." }, { "Ui_Bar.color_end", "Colour of the fill when full." },
            { "Ui_Bar.padding", "Space around the fill." }, { "Ui_Bar.rounding", "Radius of the corners." }, { "Ui_Bar.vertical", "Fills upwards." },
            { "Ui_Button.action", "Action of the input that it presses." }, { "Ui_Button.sound", "Sound of the click." }, { "Ui_Button.enabled", "False: it cannot be clicked." },
            { "Ui_List.vertical", "One under another." }, { "Ui_List.stretch", "Children take the whole width or height." },
            { "Ui_List.fit", "The list takes the size of its children." }, { "Ui_List.spacing", "Space between children." },
            { "Ui_List.padding", "Space around them." }, { "Ui_List.align", "Where they go across the list, from 0 to 1." },
            { "Ui_Grid.cell", "Size of each cell." }, { "Ui_Grid.spacing", "Space between cells." }, { "Ui_Grid.padding", "Space around them." },
            { "Ui_Grid.columns", "Cells in each row; 0 as many as fit." }, { "Ui_Grid.fit", "The grid takes the height of its rows." },
            { "Ui_Scroll.horizontal", "It moves sideways." }, { "Ui_Scroll.vertical", "It moves up and down." }, { "Ui_Scroll.offset", "How far it has moved." },
            { "Ui_Scroll.speed", "Units for each step of the wheel." }, { "Ui_Scroll.bar", "Whether it has a bar." },
            { "Ui_Size.minimum", "Never smaller than this inside a list." }, { "Ui_Size.preferred", "Size that it asks a list for." },
            { "Ui_Size.flexible", "Share of the space that is left." },
            { "Ui_Fit.width", "Takes the width of what it holds." }, { "Ui_Fit.height", "Takes the height of what it holds." },
            { "Ui_Follow.target", "Object of the world that it follows." }, { "Ui_Follow.offset", "From the target, in the world." },
        };

        std::string unity_name (const std::string & key, const std::string & otherwise, bool capital)
        {
            const auto found = unity_names.find (key);

            return found != unity_names.end () ? found->second : camel (otherwise, capital);
        }

        /// The class of one component.
        std::string write_class (const Type_Registry::Component_Type & type)
        {
            Cs_Lister lister;
            Registry  registry;

            const Entity entity = registry.create ();
            type.add   (registry, entity);
            type.visit (registry, entity, lister);
            if (type.state) type.state (registry, entity, lister);

            const std::string name = unity_name (type.name, type.name, true);

            std::string enums, members;

            for (const Member & member : lister.members)
            {
                const std::string key      = type.name + "." + member.name;
                const std::string property = unity_name (key, member.name, false);
                const auto        said     = descriptions.find (key);
                const std::string field    = "\"" + member.name + "\"u8";
                const std::string summary  = said != descriptions.end () ? said->second : "The " + member.name + " of the component.";

                std::string kind, read, write = "Set(" + field + ", value)";

                switch (member.kind)
                {
                    case Kind::toggle:   kind = "bool";       read = "GetBool";       break;
                    case Kind::number:   kind = "float";      read = "GetFloat";      break;
                    case Kind::whole:    kind = "int";        read = "GetInt";        break;
                    case Kind::text:     kind = "string";     read = "GetString";     break;
                    case Kind::vec2:     kind = "Vector2";    read = "GetVector2";    break;
                    case Kind::vec3:     kind = "Vector3";    read = "GetVector3";    break;
                    case Kind::color:    kind = "Color";      read = "GetColor";      break;
                    case Kind::rotation: kind = "Quaternion"; read = "GetQuaternion"; break;
                    case Kind::object:   kind = "GameObject"; read = "GetObject";     break;
                    case Kind::asset:    kind = member.type;  read = "GetString";     write = "Set(" + field + ", value?.path)"; break;

                    case Kind::choice:
                    {
                        kind  = name + camel (member.name, true);
                        read  = "GetInt";
                        write = "Set(" + field + ", (int)value)";

                        enums += "    /// <summary>The choices of " + name + "." + property + ".</summary>\r\n    public enum " + kind + "\r\n    {\r\n";

                        for (const std::string & option : member.options)
                        {
                            enums += "        /// <summary>" + option + "</summary>\r\n        " + camel (option, true) + ",\r\n";
                        }

                        enums += "    }\r\n\r\n";
                        break;
                    }

                    default: continue;
                }

                const std::string get = member.kind == Kind::choice ? "(" + kind + ")" + read + "(" + field + ")" : read + "(" + field + ")";

                members += "        /// <summary>" + summary + "</summary>\r\n"
                           "        public " + kind + " " + property + " { get => " + get + "; set => " + write + "; }\r\n";
            }

            return enums +
                   "    /// <summary>The component " + type.name + " of the engine.</summary>\r\n"
                   "    [Native(\"" + type.name + "\")]\r\n"
                   "    public sealed partial class " + name + " : Component\r\n"
                   "    {\r\n" + members + "    }\r\n";
        }

        std::string write_file (const std::string & from, const Type_Registry & types, const Type_Registry * without)
        {
            std::string classes;

            for (const Type_Registry::Component_Type & type : types.components ())
            {
                // Transform and Name are written by hand; the folders are of the editor.
                if (!type.is_offered || type.name == "Transform" || type.name == "Name") continue;
                if (without && without->find_component (type.name)) continue;

                classes += (classes.empty () ? "" : "\r\n") + write_class (type);
            }

            if (classes.empty ()) return {};

            return "// Copyright (c) 2026 Miguel Rodriguez Gallego\r\n"
                   "// This code is released under the MIT License.\r\n"
                   "\r\n"
                   "// Written from " + from + ". Do not edit.\r\n"
                   "\r\n"
                   "namespace Genesis\r\n"
                   "{\r\n" + classes + "}\r\n";
        }

    }

    std::vector< Cs_Entry > cs_component_entries ()
    {
        return
        {
            cs_entry< &has_component    > ("has_component"),
            cs_entry< &add_component    > ("add_component"),
            cs_entry< &remove_component > ("remove_component"),
            cs_entry< &get_component    > ("get_component"),
            cs_entry< &set_component    > ("set_component"),
        };
    }

    Cs_Value to_cs (const Script_Value & value)
    {
        Cs_Value result;
        result.kind = Cs_Value::empty;

        const auto numbers = [&result] (Kind kind, const float * from, int count)
        {
            result.kind = int(kind);
            std::copy_n (from, count, result.v);
        };

        if      (const bool         * flag   = std::get_if< bool         >(&value)) { result.kind = int(Kind::toggle); result.whole  = *flag ? 1 : 0; }
        else if (const double       * number = std::get_if< double       >(&value)) { result.kind = int(Kind::number); result.number = *number; }
        else if (const std::int64_t * whole  = std::get_if< std::int64_t >(&value)) { result.kind = int(Kind::whole);  result.whole  = *whole; }
        else if (const Script_Link  * link   = std::get_if< Script_Link  >(&value)) { result.kind = int(Kind::object); result.entity = link->entity; }
        else if (const std::string  * text   = std::get_if< std::string  >(&value))
        {
            result.kind  = int(Kind::text);
            result.data  = text->data ();
            result.count = int(text->size ());
        }
        else if (const glm::vec2 * two   = std::get_if< glm::vec2 >(&value)) numbers (Kind::vec2,     &two->x,   2);
        else if (const glm::vec3 * three = std::get_if< glm::vec3 >(&value)) numbers (Kind::vec3,     &three->x, 3);
        else if (const glm::quat * turn  = std::get_if< glm::quat >(&value)) numbers (Kind::rotation, &turn->x,  4);

        return result;                                   // a list of points does not cross yet
    }

    Script_Value from_cs (const Cs_Value & value)
    {
        if (value.kind == Cs_Value::empty) return {};

        switch (Kind(value.kind))
        {
            case Kind::toggle:   return value.whole != 0;
            case Kind::number:   return value.number;
            case Kind::whole:    return value.whole;
            case Kind::text:     return std::string(static_cast< const char * >(value.data), std::size_t(value.count));
            case Kind::vec2:     return glm::vec2(value.v[0], value.v[1]);
            case Kind::vec3:
            case Kind::color:    return glm::vec3(value.v[0], value.v[1], value.v[2]);
            case Kind::rotation: return glm::quat (value.v[3], value.v[0], value.v[1], value.v[2]);
            case Kind::object:   return Script_Link{ value.entity };
            default:             return {};
        }
    }

    std::vector< std::pair< std::string, Script_Value > > cs_collect (const std::function< void (Archive &) > & describe)
    {
        Cs_Archive archive (Cs_Archive::Mode::collect);
        describe (archive);
        return std::move(archive.all);
    }

    void cs_publish (const Type_Registry::Event_Type & type, Event_Bus & events, std::vector< std::pair< std::string, Script_Value > > values)
    {
        Cs_Archive archive (Cs_Archive::Mode::assign);
        archive.all = std::move(values);
        type.publish (events, archive);
    }

    std::string write_component_bindings ()
    {
        Type_Registry types;
        register_engine_types (types);

        return write_file ("the reflect of each component by Genesis_Engine_Tests.exe --write-bindings", types, nullptr);
    }

    std::string write_game_bindings (const Type_Registry & types)
    {
        Type_Registry engine_types;
        register_engine_types (engine_types);

        return write_file ("the components of the game by the engine", types, &engine_types);
    }

}
