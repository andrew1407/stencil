//! A tool's `inputSchema` and `outputSchema` from its Rust type: JSON Schema 2020-12, as the
//! protocol requires, with an object root and without the wrapper type's title and doc.

use schemars::generate::SchemaSettings;
use schemars::JsonSchema;
use serde_json::Value;

pub fn input_schema<T: JsonSchema>() -> Value {
    object_root::<T>("inputSchema")
}

pub fn output_schema<T: JsonSchema>() -> Value {
    object_root::<T>("outputSchema")
}

fn object_root<T: JsonSchema>(purpose: &str) -> Value {
    let generator = SchemaSettings::draft2020_12().into_generator();
    let schema = serde_json::to_value(generator.into_root_schema_for::<T>())
        .expect("a JSON schema serializes");
    let Value::Object(mut root) = schema else { panic!("a {purpose} that is not an object") };
    assert!(root.get("type") == Some(&Value::from("object")), "a {purpose} needs an object root");
    root.remove("title");
    root.remove("description");
    Value::Object(root)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A doc'd wrapper.
    #[derive(JsonSchema)]
    #[allow(dead_code)]
    struct Wrapper {
        name: String,
        size: Option<u32>,
    }

    #[test]
    fn the_root_is_an_untitled_2020_12_object() {
        let schema = input_schema::<Wrapper>();
        assert_eq!(schema["$schema"], "https://json-schema.org/draft/2020-12/schema");
        assert_eq!(schema["type"], "object");
        assert_eq!(schema["required"], serde_json::json!(["name"]));
        assert!(schema.get("title").is_none() && schema.get("description").is_none());
    }
}
