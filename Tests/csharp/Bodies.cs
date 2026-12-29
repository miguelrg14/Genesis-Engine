// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System.Collections;
using Genesis;

// On a ball that falls through a trigger on to a floor.
public class Bodies : Behaviour
{
    public int done;

    private string met = "";
    private float speed, up;

    void OnTriggerEnter(GameObject other) => met += "+" + other.name;
    void OnTriggerExit(GameObject other) => met += "-" + other.name;

    IEnumerator OnCollisionEnter(Collision collision)
    {
        if (collision.gameObject.name != "floor") yield break;
        speed = collision.speed;
        up = collision.normal.y;
    }

    IEnumerator Start()
    {
        var floor = GameObject.Find("floor");

        Check.That(Physics.Raycast(new Vector3(3, 5, 0), Vector3.down, out RaycastHit hit));
        Check.That(hit.collider.gameObject == floor && hit.transform == floor.transform);
        Check.Near(hit.point, new Vector3(3, 0.5f, 0));
        Check.Near(hit.normal, Vector3.up);
        Check.Near(hit.distance, 4.5f);
        Check.That(!Physics.Raycast(new Vector3(3, 5, 0), Vector3.up) && !Physics.Raycast(new Vector3(3, 5, 0), Vector3.down, 1f));
        Check.That(!Physics.Raycast(new Ray(new Vector3(3, 5, 0), Vector3.down), out _, 10f, floor));

        Check.That(Physics.OverlapSphere(new Vector3(3, 0, 0), 0.2f).Length == 1);
        var found = new GameObject[4];
        Check.That(Physics.OverlapSphereNonAlloc(new Vector3(3, 0, 0), 0.2f, found) == 1 && found[0] == floor);

        yield return new WaitForSeconds(2f);
        Check.That(met == "+hoop-hoop", $"met is '{met}', speed {speed}, up {up}, at {transform.position}");
        Check.That(speed > 0f && up > 0.9f);

        var body = GetComponent<Rigidbody>();
        body.AddForce(Vector3.up * 3f, ForceMode.VelocityChange);
        yield return null;
        Check.That(body.velocity.y > 1f);

        body.velocity = new Vector3(2, 0, 0);
        yield return null;
        Check.That(body.velocity.x > 1f);

        done = 1;
    }
}
