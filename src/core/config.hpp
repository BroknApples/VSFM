#ifndef CONFIG_HPP
#define CONFIG_HPP


#include <string>
#include <fstream>

#include "../misc/printer.hpp"
#include "../misc/json_reader.hpp"


#define VSFM_VERSION "pre-alpha v1.0"


namespace fs = std::filesystem;


/**
 * @brief Configuration class
 * 
 * ------------------
 * 
 * STATIC ONLY CLASS
 */
class Config {
  public:
    /**
     * @brief Defines the Keys used in the config file. 
     * 
     * NOTE: Had to use a static-only struct instead of a
     *       namespace since its nested within a class.
     * 
     * ------------------
     * 
     * STATIC ONLY STRUCT
     */
    struct Keys {
      /**
       * @brief Enforce Static Class
       */
      Keys() = delete;


      /******************************************
      **************** Constants ****************
      ******************************************/

      inline static const std::string SEPERATOR = ".";


      /** Section: Window Settings */
      inline static const std::string WINDOW_SETTINGS_SECTION = "Window Settings";
      inline static const std::string WINDOW_WIDTH                  = WINDOW_SETTINGS_SECTION + SEPERATOR + "Window Width";
      inline static const std::string WINDOW_HEIGHT                 = WINDOW_SETTINGS_SECTION + SEPERATOR + "Window Height";
      inline static const std::string STYLESHEET_PATH               = WINDOW_SETTINGS_SECTION + SEPERATOR + "Stylesheet Path";


      /** Section: Filesystem Settings */
      inline static const std::string FILESYSTEM_SETTINGS_SECTION = "Filesystem Settings";
      inline static const std::string DEFAULT_DIRECTORY             = FILESYSTEM_SETTINGS_SECTION + SEPERATOR + "Default Directory";


      /** Section: Merge Settings */
      inline static const std::string MERGE_SETTINGS_SECTION = "Merge Settings";
    };
  

  private:
    /** Object containing the json data */
    inline static JsonReader _config_json{};

      
    /** Path to the config file */
    inline static const std::string _CONFIG_FILE_PATH = "config/config.json";

    /**
     * Built-in config, used when the config file is missing or broken. Also written out as the
     * config file when one doesn't exist yet. NOTE: Keep in sync with 'config/config.json'.
     */
    inline static const std::string _DEFAULT_CONFIG_JSON = R"({
  "Window Settings": {
    "Window Width": 1280,
    "Window Height": 720,
    "Stylesheet Path": "config/stylesheets/default_dark.json"
  },
  "Filesystem Settings": {
    "Default Directory": "/"
  },
  "Merge Settings": {}
})";

    /** Has the config system been initialized yet? */
    inline static bool _initialized = false;


  public:
    /**
     * @brief Enforce Static Class
     */
    Config() = delete;


    /**
     * @brief Initialize the config. If the config file doesn't exist, the built-in defaults are used
     *        and written to that path. If the file is broken, the built-in defaults are used, but the
     *        file is NOT overwritten so it can be fixed by hand.
     * @param config_file_path: Path to the config file. Default = "config/config.json"
     * @returns bool: True/False of initialization success.
     */
    static bool init(const fs::path& config_file_path = fs::path{}) {
      // Use the default if no value is passed
      const fs::path CONFIG_PATH = (config_file_path != fs::path{}) ? config_file_path.lexically_normal() : fs::path{_CONFIG_FILE_PATH};

      // Config file exists, so use it.
      std::error_code ec; // NOTE: error_code version so a permissions issue doesn't throw.
      if (fs::exists(CONFIG_PATH, ec)) {
        if (_config_json.loadFromFile(CONFIG_PATH)) {
          _initialized = true;
          return true;
        }

        eprintln("Warning: Config file '", CONFIG_PATH, "' could not be read, using the default settings instead.");
        if (!_config_json.loadFromString(_DEFAULT_CONFIG_JSON)) return false;
        _initialized = true;
        return true;
      }

      // No config file yet (first launch), so use the defaults and save them for next time.
      if (!_config_json.loadFromString(_DEFAULT_CONFIG_JSON)) return false;

      fs::create_directories(CONFIG_PATH.parent_path(), ec);
      if (ec || !_config_json.saveToFile(CONFIG_PATH, 2)) {
        // Not being able to save is fine (read-only folder, etc.), the defaults are still loaded.
        eprintln("Warning: Could not create the config file '", CONFIG_PATH, "', using the default settings.");
      }
      else {
        println("Created a default config file at '", CONFIG_PATH, "'.");
      }

      _initialized = true;
      return true;
    }


    /**
     * @brief Has the Config system been initialized yet? (Has Config::init() been called?)
     * @returns bool: True/False of initialization status.
     */
    static const bool isInitialized() {
      return _initialized;
    }

    
    /**
     * Wrapper on the JsonReader's 'get()' func. 
     * 
     * @brief Generic getter with default value
     * @param key: Key to get the value of
     * @param default_value: Default value if the key doesn't exist
     * @tparam T: Type of the value to get
     * @returns T: Data gathered from the config.
     */
    template <typename T>
    static T get(const std::string& key, const T& default_value = T{}) {
      return _config_json.get(key, default_value, Keys::SEPERATOR);
    }


    /**
     * Wrapper on the JsonReader's 'getString()' func. 
     * 
     * @brief Get a string from the json
     * @param key: Key to read the json at
     * @param def: Default value returned if the key does not exist.
     * @returns std::string: String gathered from the config.
     */
    static std::string getString(const std::string& key, const std::string& def = "") {
      return _config_json.getString(key, def, Keys::SEPERATOR);
    }


    /**
     * Wrapper on the JsonReader's 'getInt()' func. 
     * 
     * @brief Get an integer from the json
     * @param key: Key to read the json at
     * @param def: Default value returned if the key does not exist.
     * @returns int: Integer gathered from the config.
     */
    static int getInt(const std::string& key, int def = 0) {
      return _config_json.getInt(key, def, Keys::SEPERATOR);
    }


    /**
     * Wrapper on the JsonReader's 'getDouble()' func. 
     * 
     * @brief Get a double from the json
     * @param key: Key to read the json at
     * @param def: Default value returned if the key does not exist.
     * @returns double: Double gathered from the config.
     */
    static double getDouble(const std::string& key, double def = 0.0) {
      return _config_json.getDouble(key, def, Keys::SEPERATOR);
    }

    /**
     * Wrapper on the JsonReader's 'getBool()' func. 
     * 
     * @brief Get a boolean from the json
     * @param key: Key to read the json at
     * @param def: Default value returned if the key does not exist.
     * @returns bool: Boolean gathered from the config.
     */
    static bool getBool(const std::string& key, bool def = false) {
      return _config_json.getBool(key, def, Keys::SEPERATOR);
    }
};


#endif // CONFIG_HPP
