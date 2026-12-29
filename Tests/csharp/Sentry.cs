// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using Genesis;

// Game/assets/scripts/sentry.lua in C#: a guard that walks between two points (lists come later), and comes
// to look at the player when it sees it.
public class Sentry : MonoBehaviour
{
    public Vector3 first = new(-4f, 0f, 0f);
    public Vector3 second = new(4f, 0f, 0f);
    public float speed = 2f;
    public float sight = 7f;                                // how far it sees
    public float close = 1.6f;                              // it does not come nearer than this

    private GameObject player;
    private bool to_second;

    void Awake()
    {
        player = GameObject.Find("Player");                 // looked for once, and kept
        Events.On("picked_up", e => speed += 0.5f * e.Get<int>("points"));
    }

    private bool SeesPlayer()
    {
        if (!player) return false;

        Vector3 eyes = transform.position + Vector3.up;
        Vector3 way = player.transform.position + Vector3.up - eyes;
        float far = way.magnitude;

        // A ray needs a direction: in the first frame both can still be at the same place.
        if (far == 0f || far > sight) return false;

        // Nothing in between: the first thing that the ray finds is the player.
        return Physics.Raycast(eyes, way.normalized, out RaycastHit hit, sight, gameObject) && hit.gameObject == player;
    }

    void Update()
    {
        Vector3 here = transform.localPosition;
        bool chases = SeesPlayer();
        Vector3 goal = chases ? player.transform.localPosition : to_second ? second : first;
        Vector3 way = goal - here;
        way.y = 0f;
        float left = way.magnitude - (chases ? close : 0f);

        if (way.magnitude > 0.01f) transform.LookAt(here + way);

        if (left > 0.05f) transform.localPosition += way.normalized * Mathf.Min(speed * Time.deltaTime, left);
        else if (!chases) to_second = !to_second;
    }
}
