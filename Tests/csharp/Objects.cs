// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections;
using System.Reflection;
using Genesis;

public class Objects : Behaviour
{
    public int done;

    private string heard = "";
    private int points;

    void Hello(string text, int number) => heard += text + number;
    void Plain() => heard += "plain";

    IEnumerator Start()
    {
        var box = GameObject.Find("box");
        var child = GameObject.Find("child");

        Check.That(box != null && child != null && GameObject.Find("nobody") == null);
        Check.That(box == GameObject.Find("box") && box.name == "box" && box != child);
        Check.That(GameObject.FindAll("box").Length == 1);

        Transform parent = box.transform;
        child.transform.SetParent(parent);
        Check.That(child.transform.parent == parent && parent.childCount == 1 && parent.GetChild(0).name == "child");
        Check.That(parent.Find("child") == child.transform && child.transform.root == parent);
        foreach (Transform each in parent) Check.That(each.gameObject == child);

        parent.position = new Vector3(2, 0, 0);
        parent.eulerAngles = new Vector3(0, 90, 0);
        parent.localScale = new Vector3(2, 2, 2);
        child.transform.localPosition = new Vector3(0, 0, -1);
        yield return null;                                  // the matrices of the world are written after the scripts

        Check.Near(child.transform.position, new Vector3(0, 0, 0));
        Check.Near(parent.TransformPoint(new Vector3(0, 0, -1)), child.transform.position);
        Check.Near(parent.InverseTransformPoint(child.transform.position), new Vector3(0, 0, -1));

        parent.LookAt(new Vector3(2, 0, -5));
        Check.Near(parent.forward, Vector3.forward);

        child.transform.parent = null;
        Check.That(parent.childCount == 0);

        // Components and scripts.
        Check.That(box.GetComponent<Light>() == null && !box.TryGetComponent(out Light _));
        Light light = box.AddComponent<Light>();
        light.intensity = 3f;
        light.color = new Color(1, 0, 0);
        Check.That(box.GetComponent<Light>() == light && light.intensity == 3f && light.color == new Color(1, 0, 0));
        Check.That(light.gameObject == box && GetComponent<Objects>() == this && gameObject.GetComponent<Behaviour>() != null);

        Destroy(light);
        yield return null;
        Check.That(light.gameObject.GetComponent<Light>() == null);
        Check.Throws<MissingReferenceException>(() => light.intensity = 1f);

        // Every component of the engine: added, and each value read, written and read again.
        int seen = 0;

        foreach (Type type in typeof(Component).Assembly.GetExportedTypes())
        {
            if (!type.IsSubclassOf(typeof(Component)) || type == typeof(Transform) || type.IsAbstract || type.IsSubclassOf(typeof(Behaviour))) continue;

            var made = new GameObjectMaker(type);
            var on = GameObject.Find("shelf");
            object component = made.Add(on);
            Check.That(component != null);
            ++seen;

            foreach (PropertyInfo each in type.GetProperties(BindingFlags.Instance | BindingFlags.Public | BindingFlags.DeclaredOnly))
            {
                if (!each.CanWrite) continue;

                try
                {
                    object value = each.GetValue(component);
                    each.SetValue(component, value);
                    Check.That(Equals(each.GetValue(component), value));
                }
                catch (TargetInvocationException exception)
                {
                    // Those that write to the physics want a body in it.
                    if (each.Name != "velocity" && each.Name != "linearVelocity" && each.Name != "angularVelocity")
                        throw new Exception($"{type.Name}.{each.Name}: {exception.InnerException.Message}");
                }
            }
        }

        Check.That(seen >= 15);

        // Prefabs.
        Prefab coin = "prefabs/coin.json";
        GameObject copy = Instantiate(coin, new Vector3(1, 2, 3), Quaternion.identity);
        Check.That(copy != null && copy.name == "coin");
        Check.Near(copy.transform.position, new Vector3(1, 2, 3));
        Check.Throws<InvalidOperationException>(() => Instantiate((Prefab)"prefabs/none.json"));
        Destroy(copy);
        Check.That(copy != null);                           // at the end of the frame, as in Unity
        yield return null;
        Check.That(copy == null);
        Check.Throws<MissingReferenceException>(() => _ = copy.transform.position);

        // Messages.
        gameObject.SendMessage("Hello", "hi", 3);
        gameObject.SendMessage("Plain");
        gameObject.SendMessage("Missing");
        Check.That(heard == "hi3plain");

        // Events arrive after the scripts.
        Events.On("scored", e => { points += e.Get<int>("points"); Check.That((GameObject)e["by"] == box && (string)e["how"] == "well"); });
        Events.Publish("scored", ("points", 5), ("by", box), ("how", "well"));
        Check.That(points == 0);
        yield return null;
        Check.That(points == 5);

        done = 1;
    }
}

// GetComponent with a type that is known while running.
public class GameObjectMaker
{
    private readonly Type type;

    public GameObjectMaker(Type type) { this.type = type; }

    public object Add(GameObject on) => typeof(GameObject).GetMethod("AddComponent").MakeGenericMethod(type).Invoke(on, null);
}
