// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

// Written from the reflect of each component by Genesis_Engine_Tests.exe --write-bindings. Do not edit.

namespace Genesis
{
    /// <summary>The component Velocity of the engine.</summary>
    [Native("Velocity")]
    public sealed partial class Velocity : Component
    {
        /// <summary>Units per second.</summary>
        public Vector3 linear { get => GetVector3("linear"u8); set => Set("linear"u8, value); }
        /// <summary>Radians per second around each axis.</summary>
        public Vector3 angular { get => GetVector3("angular"u8); set => Set("angular"u8, value); }
    }

    /// <summary>The component Mesh_Renderer of the engine.</summary>
    [Native("Mesh_Renderer")]
    public sealed partial class MeshRenderer : Component
    {
        /// <summary>The shape that is drawn.</summary>
        public Mesh mesh { get => GetString("mesh"u8); set => Set("mesh"u8, value?.path); }
        /// <summary>How it looks.</summary>
        public Material material { get => GetString("material"u8); set => Set("material"u8, value?.path); }
        /// <summary>False: not drawn.</summary>
        public bool visible { get => GetBool("visible"u8); set => Set("visible"u8, value); }
    }

    /// <summary>The component Animator of the engine.</summary>
    [Native("Animator")]
    public sealed partial class Animator : Component
    {
        /// <summary>The glTF file with the skeleton and the clips.</summary>
        public Model model { get => GetString("model"u8); set => Set("model"u8, value?.path); }
        /// <summary>The animation graph, if it has one.</summary>
        public AnimationGraph graph { get => GetString("graph"u8); set => Set("graph"u8, value?.path); }
        /// <summary>The clip that plays without a graph.</summary>
        public string clip { get => GetString("clip"u8); set => Set("clip"u8, value); }
        /// <summary>1 is the speed of the file.</summary>
        public float speed { get => GetFloat("speed"u8); set => Set("speed"u8, value); }
        /// <summary>Seconds to go from one clip to the next.</summary>
        public float fadeSeconds { get => GetFloat("fade_seconds"u8); set => Set("fade_seconds"u8, value); }
        /// <summary>What the head looks at.</summary>
        public GameObject lookAt { get => GetObject("look_at"u8); set => Set("look_at"u8, value); }
        /// <summary>What the left hand reaches for.</summary>
        public GameObject leftHand { get => GetObject("left_hand"u8); set => Set("left_hand"u8, value); }
        /// <summary>What the right hand reaches for.</summary>
        public GameObject rightHand { get => GetObject("right_hand"u8); set => Set("right_hand"u8, value); }
        /// <summary>How much inverse kinematics counts, from 0 to 1.</summary>
        public float ikWeight { get => GetFloat("ik_weight"u8); set => Set("ik_weight"u8, value); }
    }

    /// <summary>The component Audio_Source of the engine.</summary>
    [Native("Audio_Source")]
    public sealed partial class AudioSource : Component
    {
        /// <summary>The file that it plays.</summary>
        public AudioClip clip { get => GetString("sound"u8); set => Set("sound"u8, value?.path); }
        /// <summary>From 0 to 1.</summary>
        public float volume { get => GetFloat("volume"u8); set => Set("volume"u8, value); }
        /// <summary>1 is the pitch of the file.</summary>
        public float pitch { get => GetFloat("pitch"u8); set => Set("pitch"u8, value); }
        /// <summary>Heard from where the object is.</summary>
        public bool inWorld { get => GetBool("in_world"u8); set => Set("in_world"u8, value); }
        /// <summary>Distance at which it is no longer heard.</summary>
        public float radius { get => GetFloat("radius"u8); set => Set("radius"u8, value); }
    }

    /// <summary>The component Particle_Emitter of the engine.</summary>
    [Native("Particle_Emitter")]
    public sealed partial class ParticleSystem : Component
    {
        /// <summary>Particles per second.</summary>
        public float rate { get => GetFloat("rate"u8); set => Set("rate"u8, value); }
        /// <summary>Particles all at once, at the start.</summary>
        public int burst { get => GetInt("burst"u8); set => Set("burst"u8, value); }
        /// <summary>Seconds that each one lasts.</summary>
        public float lifetime { get => GetFloat("lifetime"u8); set => Set("lifetime"u8, value); }
        /// <summary>Units per second at the start.</summary>
        public float speed { get => GetFloat("speed"u8); set => Set("speed"u8, value); }
        /// <summary>Degrees that they open around the top of the object.</summary>
        public float spread { get => GetFloat("spread"u8); set => Set("spread"u8, value); }
        /// <summary>Radius of where they are born.</summary>
        public float radius { get => GetFloat("radius"u8); set => Set("radius"u8, value); }
        /// <summary>How much they fall.</summary>
        public float gravity { get => GetFloat("gravity"u8); set => Set("gravity"u8, value); }
        /// <summary>How fast they slow down.</summary>
        public float drag { get => GetFloat("drag"u8); set => Set("drag"u8, value); }
        /// <summary>From 0 to 1.</summary>
        public float opacity { get => GetFloat("opacity"u8); set => Set("opacity"u8, value); }
        /// <summary>Multiplies the colour.</summary>
        public float brightness { get => GetFloat("brightness"u8); set => Set("brightness"u8, value); }
        /// <summary>They add light instead of covering.</summary>
        public bool glow { get => GetBool("glow"u8); set => Set("glow"u8, value); }
        /// <summary>The object goes away with the last one.</summary>
        public bool destroyWhenDone { get => GetBool("destroy_when_done"u8); set => Set("destroy_when_done"u8, value); }
    }

    /// <summary>The component Camera of the engine.</summary>
    [Native("Camera")]
    public sealed partial class Camera : Component
    {
        /// <summary>Vertical angle of view, in degrees.</summary>
        public float fieldOfView { get => GetFloat("fov_degrees"u8); set => Set("fov_degrees"u8, value); }
        /// <summary>What is closer is not seen.</summary>
        public float nearClipPlane { get => GetFloat("near_plane"u8); set => Set("near_plane"u8, value); }
        /// <summary>What is farther is not seen.</summary>
        public float farClipPlane { get => GetFloat("far_plane"u8); set => Set("far_plane"u8, value); }
        /// <summary>Whether the game is seen through this one.</summary>
        public bool active { get => GetBool("active"u8); set => Set("active"u8, value); }
    }

    /// <summary>The component Light of the engine.</summary>
    [Native("Light")]
    public sealed partial class Light : Component
    {
        /// <summary>Colour of the light.</summary>
        public Color color { get => GetColor("color"u8); set => Set("color"u8, value); }
        /// <summary>How strong it is.</summary>
        public float intensity { get => GetFloat("intensity"u8); set => Set("intensity"u8, value); }
        /// <summary>Distance that it reaches.</summary>
        public float range { get => GetFloat("radius"u8); set => Set("radius"u8, value); }
    }

    /// <summary>The component Directional_Light of the engine.</summary>
    [Native("Directional_Light")]
    public sealed partial class DirectionalLight : Component
    {
        /// <summary>Colour of the light.</summary>
        public Color color { get => GetColor("color"u8); set => Set("color"u8, value); }
        /// <summary>How strong it is.</summary>
        public float intensity { get => GetFloat("intensity"u8); set => Set("intensity"u8, value); }
    }

    /// <summary>The component Environment of the engine.</summary>
    [Native("Environment")]
    public sealed partial class EnvironmentSettings : Component
    {
        /// <summary>A sky computed from the sun.</summary>
        public bool physicalSky { get => GetBool("physical_sky"u8); set => Set("physical_sky"u8, value); }
        /// <summary>Multiplies the sky.</summary>
        public float skyBrightness { get => GetFloat("sky_brightness"u8); set => Set("sky_brightness"u8, value); }
        /// <summary>Light that comes from above.</summary>
        public Color skyColor { get => GetColor("sky_color"u8); set => Set("sky_color"u8, value); }
        /// <summary>Light that comes from below.</summary>
        public Color groundColor { get => GetColor("ground_color"u8); set => Set("ground_color"u8, value); }
        /// <summary>Strength of the light of around.</summary>
        public float ambient { get => GetFloat("ambient"u8); set => Set("ambient"u8, value); }
        /// <summary>Brightness of the image.</summary>
        public float exposure { get => GetFloat("exposure"u8); set => Set("exposure"u8, value); }
        /// <summary>Glow of what is very bright.</summary>
        public float bloom { get => GetFloat("bloom"u8); set => Set("bloom"u8, value); }
        /// <summary>Whether there are shadows.</summary>
        public bool shadows { get => GetBool("shadows"u8); set => Set("shadows"u8, value); }
        /// <summary>How far shadows are drawn.</summary>
        public float shadowDistance { get => GetFloat("shadow_distance"u8); set => Set("shadow_distance"u8, value); }
        /// <summary>Darker corners.</summary>
        public bool occlusion { get => GetBool("occlusion"u8); set => Set("occlusion"u8, value); }
        /// <summary>Size of the corners that darken.</summary>
        public float occlusionRadius { get => GetFloat("occlusion_radius"u8); set => Set("occlusion_radius"u8, value); }
        /// <summary>How much they darken.</summary>
        public float occlusionStrength { get => GetFloat("occlusion_strength"u8); set => Set("occlusion_strength"u8, value); }
        /// <summary>Whether there is fog.</summary>
        public bool fog { get => GetBool("fog"u8); set => Set("fog"u8, value); }
        /// <summary>Distance where the fog begins.</summary>
        public float fogStart { get => GetFloat("fog_start"u8); set => Set("fog_start"u8, value); }
        /// <summary>Distance where all is fog.</summary>
        public float fogEnd { get => GetFloat("fog_end"u8); set => Set("fog_end"u8, value); }
        /// <summary>Colour of the fog.</summary>
        public Color fogColor { get => GetColor("fog_color"u8); set => Set("fog_color"u8, value); }
        /// <summary>Colour behind everything, without a sky.</summary>
        public Color clearColor { get => GetColor("clear_color"u8); set => Set("clear_color"u8, value); }
    }

    /// <summary>The component Box_Collider of the engine.</summary>
    [Native("Box_Collider")]
    public sealed partial class BoxCollider : Component
    {
        /// <summary>Half the size of the box. Unity's size is twice this.</summary>
        public Vector3 halfExtents { get => GetVector3("half_extents"u8); set => Set("half_extents"u8, value); }
        /// <summary>Centre, from the object.</summary>
        public Vector3 center { get => GetVector3("offset"u8); set => Set("offset"u8, value); }
        /// <summary>Nothing hits it; it tells what goes through.</summary>
        public bool isTrigger { get => GetBool("is_trigger"u8); set => Set("is_trigger"u8, value); }
        /// <summary>It never moves.</summary>
        public bool isStatic { get => GetBool("is_static"u8); set => Set("is_static"u8, value); }
        /// <summary>Collision layer, by number.</summary>
        public int layer { get => GetInt("layer"u8); set => Set("layer"u8, value); }
    }

    /// <summary>The choices of ShapeCollider.shape.</summary>
    public enum ShapeColliderShape
    {
        /// <summary>sphere</summary>
        Sphere,
        /// <summary>capsule</summary>
        Capsule,
        /// <summary>cylinder</summary>
        Cylinder,
        /// <summary>hull</summary>
        Hull,
        /// <summary>mesh</summary>
        Mesh,
    }

    /// <summary>The component Shape_Collider of the engine.</summary>
    [Native("Shape_Collider")]
    public sealed partial class ShapeCollider : Component
    {
        /// <summary>Sphere, capsule, cylinder, hull or mesh.</summary>
        public ShapeColliderShape shape { get => (ShapeColliderShape)GetInt("shape"u8); set => Set("shape"u8, (int)value); }
        /// <summary>Radius of the sphere, capsule or cylinder.</summary>
        public float radius { get => GetFloat("radius"u8); set => Set("radius"u8, value); }
        /// <summary>Height of the capsule or cylinder.</summary>
        public float height { get => GetFloat("height"u8); set => Set("height"u8, value); }
        /// <summary>Centre, from the object.</summary>
        public Vector3 center { get => GetVector3("offset"u8); set => Set("offset"u8, value); }
        /// <summary>Mesh of a hull or mesh shape.</summary>
        public Mesh mesh { get => GetString("mesh"u8); set => Set("mesh"u8, value?.path); }
        /// <summary>Nothing hits it; it tells what goes through.</summary>
        public bool isTrigger { get => GetBool("is_trigger"u8); set => Set("is_trigger"u8, value); }
        /// <summary>Collision layer, by number.</summary>
        public int layer { get => GetInt("layer"u8); set => Set("layer"u8, value); }
    }

    /// <summary>The component Rigid_Body of the engine.</summary>
    [Native("Rigid_Body")]
    public sealed partial class Rigidbody : Component
    {
        /// <summary>Kilograms.</summary>
        public float mass { get => GetFloat("mass"u8); set => Set("mass"u8, value); }
        /// <summary>How much it grips.</summary>
        public float friction { get => GetFloat("friction"u8); set => Set("friction"u8, value); }
        /// <summary>How much it bounces.</summary>
        public float bounciness { get => GetFloat("restitution"u8); set => Set("restitution"u8, value); }
        /// <summary>Moved by its Transform, not by forces.</summary>
        public bool isKinematic { get => GetBool("is_kinematic"u8); set => Set("is_kinematic"u8, value); }
        /// <summary>How fast it slows down.</summary>
        public float linearDamping { get => GetFloat("damping"u8); set => Set("damping"u8, value); }
        /// <summary>It never tips over.</summary>
        public bool isUpright { get => GetBool("is_upright"u8); set => Set("is_upright"u8, value); }
        /// <summary>Fast and small: it does not go through walls.</summary>
        public bool isFast { get => GetBool("is_fast"u8); set => Set("is_fast"u8, value); }
    }

    /// <summary>The choices of Joint.type.</summary>
    public enum JointType
    {
        /// <summary>fixed</summary>
        Fixed,
        /// <summary>ball</summary>
        Ball,
        /// <summary>hinge</summary>
        Hinge,
        /// <summary>slider</summary>
        Slider,
        /// <summary>spring</summary>
        Spring,
    }

    /// <summary>The component Joint of the engine.</summary>
    [Native("Joint")]
    public sealed partial class Joint : Component
    {
        /// <summary>Fixed, ball, hinge, slider or spring.</summary>
        public JointType type { get => (JointType)GetInt("type"u8); set => Set("type"u8, (int)value); }
        /// <summary>What it is joined to; null is the world.</summary>
        public GameObject other { get => GetObject("other"u8); set => Set("other"u8, value); }
        /// <summary>Point of the joint, from the object.</summary>
        public Vector3 anchor { get => GetVector3("anchor"u8); set => Set("anchor"u8, value); }
        /// <summary>Axis of a hinge or slider.</summary>
        public Vector3 axis { get => GetVector3("axis"u8); set => Set("axis"u8, value); }
        /// <summary>Whether min and max count.</summary>
        public bool hasLimits { get => GetBool("has_limits"u8); set => Set("has_limits"u8, value); }
        /// <summary>Lower limit: degrees or units.</summary>
        public float min { get => GetFloat("min"u8); set => Set("min"u8, value); }
        /// <summary>Upper limit: degrees or units.</summary>
        public float max { get => GetFloat("max"u8); set => Set("max"u8, value); }
        /// <summary>Speed that the motor wants.</summary>
        public float motorSpeed { get => GetFloat("motor_speed"u8); set => Set("motor_speed"u8, value); }
        /// <summary>Force of the motor; 0 is off.</summary>
        public float motorForce { get => GetFloat("motor_force"u8); set => Set("motor_force"u8, value); }
        /// <summary>Of a spring.</summary>
        public float stiffness { get => GetFloat("stiffness"u8); set => Set("stiffness"u8, value); }
        /// <summary>Of a spring.</summary>
        public float damping { get => GetFloat("damping"u8); set => Set("damping"u8, value); }
        /// <summary>Force that breaks it; 0 never.</summary>
        public float breakForce { get => GetFloat("break_force"u8); set => Set("break_force"u8, value); }
        /// <summary>Whether the two bodies hit each other.</summary>
        public bool collide { get => GetBool("collide"u8); set => Set("collide"u8, value); }
    }

    /// <summary>The component Character of the engine.</summary>
    [Native("Character")]
    public sealed partial class CharacterController : Component
    {
        /// <summary>Radius of its capsule.</summary>
        public float radius { get => GetFloat("radius"u8); set => Set("radius"u8, value); }
        /// <summary>Height of its capsule.</summary>
        public float height { get => GetFloat("height"u8); set => Set("height"u8, value); }
        /// <summary>Highest step that it climbs.</summary>
        public float stepOffset { get => GetFloat("step_height"u8); set => Set("step_height"u8, value); }
        /// <summary>Steepest floor that it walks on, in degrees.</summary>
        public float slopeLimit { get => GetFloat("max_slope"u8); set => Set("max_slope"u8, value); }
        /// <summary>Multiplies gravity.</summary>
        public float gravity { get => GetFloat("gravity"u8); set => Set("gravity"u8, value); }
        /// <summary>How hard it pushes bodies.</summary>
        public float pushForce { get => GetFloat("push_force"u8); set => Set("push_force"u8, value); }
        /// <summary>Collision layer, by number.</summary>
        public int layer { get => GetInt("layer"u8); set => Set("layer"u8, value); }
        /// <summary>What it wants to do, units per second. Write it every frame; gravity is added to y.</summary>
        public Vector3 velocity { get => GetVector3("velocity"u8); set => Set("velocity"u8, value); }
        /// <summary>Standing on something.</summary>
        public bool isGrounded { get => GetBool("is_grounded"u8); set => Set("is_grounded"u8, value); }
        /// <summary>Normal of the floor under it.</summary>
        public Vector3 groundNormal { get => GetVector3("ground_normal"u8); set => Set("ground_normal"u8, value); }
        /// <summary>What it stands on.</summary>
        public GameObject ground { get => GetObject("ground"u8); set => Set("ground"u8, value); }
        /// <summary>Speed of the fall that has just ended.</summary>
        public float landingSpeed { get => GetFloat("landing_speed"u8); set => Set("landing_speed"u8, value); }
    }

    /// <summary>The choices of UiCanvas.scaling.</summary>
    public enum UiCanvasScaling
    {
        /// <summary>fit</summary>
        Fit,
        /// <summary>width</summary>
        Width,
        /// <summary>height</summary>
        Height,
        /// <summary>mix</summary>
        Mix,
        /// <summary>pixels</summary>
        Pixels,
    }

    /// <summary>The component Ui_Canvas of the engine.</summary>
    [Native("Ui_Canvas")]
    public sealed partial class UiCanvas : Component
    {
        /// <summary>Size that the layout is made for.</summary>
        public Vector2 reference { get => GetVector2("reference"u8); set => Set("reference"u8, value); }
        /// <summary>Higher ones are drawn on top.</summary>
        public int order { get => GetInt("order"u8); set => Set("order"u8, value); }
        /// <summary>False: not drawn.</summary>
        public bool visible { get => GetBool("visible"u8); set => Set("visible"u8, value); }
        /// <summary>While it is seen it has the keyboard and the gamepad.</summary>
        public bool menu { get => GetBool("menu"u8); set => Set("menu"u8, value); }
        /// <summary>How it grows with the window.</summary>
        public UiCanvasScaling scaling { get => (UiCanvasScaling)GetInt("scaling"u8); set => Set("scaling"u8, (int)value); }
        /// <summary>Between width (0) and height (1) with Mix.</summary>
        public float match { get => GetFloat("match"u8); set => Set("match"u8, value); }
        /// <summary>Keeps away from the edges of a TV or a phone.</summary>
        public bool safeArea { get => GetBool("safe_area"u8); set => Set("safe_area"u8, value); }
    }

    /// <summary>The component Ui_Element of the engine.</summary>
    [Native("Ui_Element")]
    public sealed partial class UiElement : Component
    {
        /// <summary>Anchor of its lower corner, from 0 to 1 of the parent.</summary>
        public Vector2 anchorMin { get => GetVector2("anchor_min"u8); set => Set("anchor_min"u8, value); }
        /// <summary>Anchor of its upper corner.</summary>
        public Vector2 anchorMax { get => GetVector2("anchor_max"u8); set => Set("anchor_max"u8, value); }
        /// <summary>Point of itself that goes to the anchor.</summary>
        public Vector2 pivot { get => GetVector2("pivot"u8); set => Set("pivot"u8, value); }
        /// <summary>From the anchor.</summary>
        public Vector2 position { get => GetVector2("position"u8); set => Set("position"u8, value); }
        /// <summary>Size, or what is added to the anchors.</summary>
        public Vector2 size { get => GetVector2("size"u8); set => Set("size"u8, value); }
        /// <summary>From 0 to 1, also of what is inside.</summary>
        public float opacity { get => GetFloat("opacity"u8); set => Set("opacity"u8, value); }
        /// <summary>Higher ones are drawn on top.</summary>
        public int order { get => GetInt("order"u8); set => Set("order"u8, value); }
        /// <summary>False: not drawn.</summary>
        public bool visible { get => GetBool("visible"u8); set => Set("visible"u8, value); }
    }

    /// <summary>The component Ui_Image of the engine.</summary>
    [Native("Ui_Image")]
    public sealed partial class UiImage : Component
    {
        /// <summary>The picture; none is a plain colour.</summary>
        public Texture texture { get => GetString("texture"u8); set => Set("texture"u8, value?.path); }
        /// <summary>Colour, or tint of the picture.</summary>
        public Color color { get => GetColor("color"u8); set => Set("color"u8, value); }
        /// <summary>From color to colorEnd.</summary>
        public bool gradient { get => GetBool("gradient"u8); set => Set("gradient"u8, value); }
        /// <summary>Second colour of the gradient.</summary>
        public Color colorEnd { get => GetColor("color_end"u8); set => Set("color_end"u8, value); }
        /// <summary>From 0 to 1.</summary>
        public float opacity { get => GetFloat("opacity"u8); set => Set("opacity"u8, value); }
        /// <summary>Radius of the corners.</summary>
        public float rounding { get => GetFloat("rounding"u8); set => Set("rounding"u8, value); }
        /// <summary>Width of the border.</summary>
        public float border { get => GetFloat("border"u8); set => Set("border"u8, value); }
        /// <summary>Colour of the border.</summary>
        public Color borderColor { get => GetColor("border_color"u8); set => Set("border_color"u8, value); }
        /// <summary>The picture is not stretched.</summary>
        public bool keepAspect { get => GetBool("keep_aspect"u8); set => Set("keep_aspect"u8, value); }
        /// <summary>Margin that is not stretched, for panels.</summary>
        public float slice { get => GetFloat("slice"u8); set => Set("slice"u8, value); }
    }

    /// <summary>The component Ui_Text of the engine.</summary>
    [Native("Ui_Text")]
    public sealed partial class UiText : Component
    {
        /// <summary>What it says.</summary>
        public string text { get => GetString("text"u8); set => Set("text"u8, value); }
        /// <summary>TrueType file.</summary>
        public Font font { get => GetString("font"u8); set => Set("font"u8, value?.path); }
        /// <summary>Height of the letters.</summary>
        public float size { get => GetFloat("size"u8); set => Set("size"u8, value); }
        /// <summary>Colour of the letters.</summary>
        public Color color { get => GetColor("color"u8); set => Set("color"u8, value); }
        /// <summary>0 left or top, 1 right or bottom.</summary>
        public Vector2 alignment { get => GetVector2("alignment"u8); set => Set("alignment"u8, value); }
        /// <summary>Goes to another line when it does not fit.</summary>
        public bool wrap { get => GetBool("wrap"u8); set => Set("wrap"u8, value); }
        /// <summary>Width of the outline.</summary>
        public float outline { get => GetFloat("outline"u8); set => Set("outline"u8, value); }
        /// <summary>Colour of the outline.</summary>
        public Color outlineColor { get => GetColor("outline_color"u8); set => Set("outline_color"u8, value); }
    }

    /// <summary>The component Ui_Bar of the engine.</summary>
    [Native("Ui_Bar")]
    public sealed partial class UiBar : Component
    {
        /// <summary>From 0 to 1.</summary>
        public float value { get => GetFloat("value"u8); set => Set("value"u8, value); }
        /// <summary>Colour of the fill.</summary>
        public Color color { get => GetColor("color"u8); set => Set("color"u8, value); }
        /// <summary>Colour of the fill when full.</summary>
        public Color colorEnd { get => GetColor("color_end"u8); set => Set("color_end"u8, value); }
        /// <summary>Space around the fill.</summary>
        public float padding { get => GetFloat("padding"u8); set => Set("padding"u8, value); }
        /// <summary>Radius of the corners.</summary>
        public float rounding { get => GetFloat("rounding"u8); set => Set("rounding"u8, value); }
        /// <summary>Fills upwards.</summary>
        public bool vertical { get => GetBool("vertical"u8); set => Set("vertical"u8, value); }
    }

    /// <summary>The component Ui_Button of the engine.</summary>
    [Native("Ui_Button")]
    public sealed partial class UiButton : Component
    {
        /// <summary>Action of the input that it presses.</summary>
        public string action { get => GetString("action"u8); set => Set("action"u8, value); }
        /// <summary>Sound of the click.</summary>
        public AudioClip sound { get => GetString("sound"u8); set => Set("sound"u8, value?.path); }
        /// <summary>False: it cannot be clicked.</summary>
        public bool enabled { get => GetBool("enabled"u8); set => Set("enabled"u8, value); }
    }

    /// <summary>The component Ui_List of the engine.</summary>
    [Native("Ui_List")]
    public sealed partial class UiList : Component
    {
        /// <summary>One under another.</summary>
        public bool vertical { get => GetBool("vertical"u8); set => Set("vertical"u8, value); }
        /// <summary>Children take the whole width or height.</summary>
        public bool stretch { get => GetBool("stretch"u8); set => Set("stretch"u8, value); }
        /// <summary>The list takes the size of its children.</summary>
        public bool fit { get => GetBool("fit"u8); set => Set("fit"u8, value); }
        /// <summary>Space between children.</summary>
        public float spacing { get => GetFloat("spacing"u8); set => Set("spacing"u8, value); }
        /// <summary>Space around them.</summary>
        public float padding { get => GetFloat("padding"u8); set => Set("padding"u8, value); }
        /// <summary>Where they go across the list, from 0 to 1.</summary>
        public float align { get => GetFloat("align"u8); set => Set("align"u8, value); }
    }

    /// <summary>The component Ui_Grid of the engine.</summary>
    [Native("Ui_Grid")]
    public sealed partial class UiGrid : Component
    {
        /// <summary>Size of each cell.</summary>
        public Vector2 cell { get => GetVector2("cell"u8); set => Set("cell"u8, value); }
        /// <summary>Space between cells.</summary>
        public Vector2 spacing { get => GetVector2("spacing"u8); set => Set("spacing"u8, value); }
        /// <summary>Space around them.</summary>
        public float padding { get => GetFloat("padding"u8); set => Set("padding"u8, value); }
        /// <summary>Cells in each row; 0 as many as fit.</summary>
        public int columns { get => GetInt("columns"u8); set => Set("columns"u8, value); }
        /// <summary>The grid takes the height of its rows.</summary>
        public bool fit { get => GetBool("fit"u8); set => Set("fit"u8, value); }
    }

    /// <summary>The component Ui_Scroll of the engine.</summary>
    [Native("Ui_Scroll")]
    public sealed partial class UiScroll : Component
    {
        /// <summary>It moves sideways.</summary>
        public bool horizontal { get => GetBool("horizontal"u8); set => Set("horizontal"u8, value); }
        /// <summary>It moves up and down.</summary>
        public bool vertical { get => GetBool("vertical"u8); set => Set("vertical"u8, value); }
        /// <summary>How far it has moved.</summary>
        public Vector2 offset { get => GetVector2("offset"u8); set => Set("offset"u8, value); }
        /// <summary>Units for each step of the wheel.</summary>
        public float speed { get => GetFloat("speed"u8); set => Set("speed"u8, value); }
        /// <summary>Whether it has a bar.</summary>
        public bool bar { get => GetBool("bar"u8); set => Set("bar"u8, value); }
    }

    /// <summary>The component Ui_Size of the engine.</summary>
    [Native("Ui_Size")]
    public sealed partial class UiSize : Component
    {
        /// <summary>Never smaller than this inside a list.</summary>
        public Vector2 minimum { get => GetVector2("minimum"u8); set => Set("minimum"u8, value); }
        /// <summary>Size that it asks a list for.</summary>
        public Vector2 preferred { get => GetVector2("preferred"u8); set => Set("preferred"u8, value); }
        /// <summary>Share of the space that is left.</summary>
        public Vector2 flexible { get => GetVector2("flexible"u8); set => Set("flexible"u8, value); }
    }

    /// <summary>The component Ui_Fit of the engine.</summary>
    [Native("Ui_Fit")]
    public sealed partial class UiFit : Component
    {
        /// <summary>Takes the width of what it holds.</summary>
        public bool width { get => GetBool("width"u8); set => Set("width"u8, value); }
        /// <summary>Takes the height of what it holds.</summary>
        public bool height { get => GetBool("height"u8); set => Set("height"u8, value); }
    }

    /// <summary>The component Ui_Follow of the engine.</summary>
    [Native("Ui_Follow")]
    public sealed partial class UiFollow : Component
    {
        /// <summary>Object of the world that it follows.</summary>
        public GameObject target { get => GetObject("target"u8); set => Set("target"u8, value); }
        /// <summary>From the target, in the world.</summary>
        public Vector3 offset { get => GetVector3("offset"u8); set => Set("offset"u8, value); }
    }
}
